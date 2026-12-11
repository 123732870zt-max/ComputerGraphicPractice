#pragma once

#include "Core/Core.h"
#include "Graphics/ConstantBuffer.h"

#include <d3dcompiler.h>
#include <d3d12shader.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

// Shader class
// 着色器类
class Shader
{
public:
    ID3DBlob* vs = nullptr, * ps = nullptr;
    std::vector<std::unique_ptr<ConstantBuffer>> vsConstantBuffers, psConstantBuffers;
    std::map<std::string, int> textureBindPoints;

    Shader() = default;
    ~Shader() { release(); }
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    bool init(Core* core, const std::string& vsFile, const std::string& psFile, std::string* err = nullptr)
    {
        release();
        if (!compile(vsFile, "VS", "vs_5_0", &vs, err) || !reflect(core, vs, vsConstantBuffers, false))
        {
            release(); return false;
        }
        if (!psFile.empty() && (!compile(psFile, "PS", "ps_5_0", &ps, err) || !reflect(core, ps, psConstantBuffers, true)))
        {
            release(); return false;
        }
        return true;
    }

    bool updateConstantVS(const std::string& cb, const std::string& var, const void* data)
    {
        for (auto& c : vsConstantBuffers) if (c->name == cb) return c->update(var, data); return false;
    }

    bool updateConstantPS(const std::string& cb, const std::string& var, const void* data)
    {
        for (auto& c : psConstantBuffers) if (c->name == cb) return c->update(var, data); return false;
    }

    void updateTexturePS(Core* core, const std::string& name, int heapOffset)
    {
        auto it = textureBindPoints.find(name);
        if (!core || it == textureBindPoints.end() || heapOffset < 0) return;
        UINT bp = static_cast<UINT>(it->second);
        D3D12_GPU_DESCRIPTOR_HANDLE h = core->srvHeap.gpuHandle;
        if (bp == 8) { h.ptr += (UINT64)heapOffset * core->srvHeap.incrementSize; core->getCommandList()->SetGraphicsRootDescriptorTable(3, h); return; }
        if (heapOffset < (int)bp) return;
        h.ptr += (UINT64)(heapOffset - (int)bp) * core->srvHeap.incrementSize;
        core->getCommandList()->SetGraphicsRootDescriptorTable(2, h);
    }

    void apply(Core* core)
    {
        for (auto& cb : vsConstantBuffers) { core->getCommandList()->SetGraphicsRootConstantBufferView(0, cb->getGPUAddress()); cb->next(); }
        for (auto& cb : psConstantBuffers) { core->getCommandList()->SetGraphicsRootConstantBufferView(1, cb->getGPUAddress()); cb->next(); }
    }

    void release()
    {
        vsConstantBuffers.clear(); psConstantBuffers.clear(); textureBindPoints.clear();
        if (vs) { vs->Release(); vs = nullptr; }
        if (ps) { ps->Release(); ps = nullptr; }
    }


    // Private HLSL compile with .cso cache and D3DReflect  
    // 私有编译缓存,实现自动反射
private:
    static bool compile(const std::string& path, const char* ep, const char* target, ID3DBlob** out, std::string* err)
    {
        std::string resolved = Core::resolveAssetPath(path);
        std::filesystem::path hp(resolved), cp = hp;
#ifdef _DEBUG
        cp += ".debug.cso";
#else
        cp += ".cso";
#endif
        std::error_code ec;
        if (std::filesystem::exists(cp, ec) && std::filesystem::exists(hp, ec) &&
            std::filesystem::last_write_time(cp, ec) >= std::filesystem::last_write_time(hp, ec) &&
            SUCCEEDED(D3DReadFileToBlob(cp.c_str(), out)))
            return true;

        std::ifstream f(resolved);
        if (!f.is_open()) { if (err) *err = "Cannot open shader: " + resolved; return false; }
        std::stringstream ss; ss << f.rdbuf();
        std::string src = ss.str();

        UINT flags = D3DCOMPILE_ENABLE_STRICTNESS |
#ifdef _DEBUG
            D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#else
            D3DCOMPILE_OPTIMIZATION_LEVEL1;
#endif
        ID3DBlob* eb = nullptr;
        HRESULT hr = D3DCompile(src.c_str(), src.size(), resolved.c_str(), NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, ep, target, flags, 0, out, &eb);
        if (FAILED(hr))
        {
            if (err) *err = eb ? std::string((const char*)eb->GetBufferPointer(), eb->GetBufferSize()) : ("Compile failed: " + resolved);
            if (eb) eb->Release();
            return false;
        }
        if (eb) eb->Release();
        D3DWriteBlobToFile(*out, cp.c_str(), TRUE);
        return true;
    }

    bool reflect(Core* core, ID3DBlob* blob, std::vector<std::unique_ptr<ConstantBuffer>>& outCBs, bool getTex)
    {
        ID3D12ShaderReflection* r = nullptr;
        if (FAILED(D3DReflect(blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&r)))) return false;
        D3D12_SHADER_DESC desc{}; r->GetDesc(&desc);

        std::map<std::string, UINT> cbSlots;
        for (UINT i = 0; i < desc.BoundResources; ++i)
        {
            D3D12_SHADER_INPUT_BIND_DESC b{}; r->GetResourceBindingDesc(i, &b);
            if (b.Type == D3D_SIT_CBUFFER) cbSlots[b.Name] = b.BindPoint;
            else if (getTex && b.Type == D3D_SIT_TEXTURE) textureBindPoints[b.Name] = (int)b.BindPoint;
        }
        for (UINT i = 0; i < desc.ConstantBuffers; ++i)
        {
            auto* cbr = r->GetConstantBufferByIndex(i);
            D3D12_SHADER_BUFFER_DESC cbd{}; cbr->GetDesc(&cbd);
            auto cb = std::make_unique<ConstantBuffer>();
            cb->name = cbd.Name;
            cb->bindPoint = cbSlots.count(cb->name) ? cbSlots[cb->name] : i;
            for (UINT j = 0; j < cbd.Variables; ++j)
            {
                D3D12_SHADER_VARIABLE_DESC vd{}; cbr->GetVariableByIndex(j)->GetDesc(&vd);
                cb->constantBufferData[vd.Name] = { vd.StartOffset, vd.Size };
            }
            if (!cb->init(core, cbd.Size, 4096)) { r->Release(); return false; }
            outCBs.push_back(std::move(cb));
        }
        r->Release();
        return true;
    }
};

// ShaderManager: named shader cache and forwarding helpers 
// 命名着色器，缓存管理器
class ShaderManager
{
public:
    std::map<std::string, std::unique_ptr<Shader>> shaders;
    ~ShaderManager() { release(); }

    bool load(Core* core, const std::string& name, const std::string& vs, const std::string& ps, std::string* err = nullptr)
    {
        if (shaders.count(name)) return true;
        auto s = std::make_unique<Shader>();
        if (!s->init(core, vs, ps, err)) return false;
        shaders[name] = std::move(s);
        return true;
    }
    Shader* get(const std::string& n) { auto it = shaders.find(n); return it != shaders.end() ? it->second.get() : nullptr; }
    bool updateConstantVS(const std::string& s, const std::string& cb, const std::string& v, const void* d) { auto* p = get(s); return p && p->updateConstantVS(cb, v, d); }
    bool updateConstantPS(const std::string& s, const std::string& cb, const std::string& v, const void* d) { auto* p = get(s); return p && p->updateConstantPS(cb, v, d); }
    void updateTexturePS(Core* c, const std::string& s, const std::string& t, int off) { if (auto* p = get(s)) p->updateTexturePS(c, t, off); }
    void apply(Core* c, const std::string& s) { if (auto* p = get(s)) p->apply(c); }
    void release() { shaders.clear(); }
};