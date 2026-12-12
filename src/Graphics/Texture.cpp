
#include "Graphics/Texture.h"

#pragma warning(push, 0)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#pragma warning(pop)

#include <algorithm>
#include <cstring>
#include <vector>


// Downsample MIP levels and copy aligned rows 
// MIP 降采样与行对齐复制
static void Downsample2x2(const unsigned char* src,
    unsigned int sw, unsigned int sh,
    std::vector<unsigned char>& dst,
    unsigned int dw, unsigned int dh)
{
    dst.resize((size_t)dw * dh * 4);

    for (unsigned int y = 0; y < dh; ++y)
    {
        unsigned int y0 = std::min(y * 2, sh - 1);
        unsigned int y1 = std::min(y * 2 + 1, sh - 1);

        for (unsigned int x = 0; x < dw; ++x)
        {
            unsigned int x0 = std::min(x * 2, sw - 1);
            unsigned int x1 = std::min(x * 2 + 1, sw - 1);

            const unsigned char* a = src + ((size_t)y0 * sw + x0) * 4,
                * b = src + ((size_t)y0 * sw + x1) * 4,
                * c = src + ((size_t)y1 * sw + x0) * 4,
                * d = src + ((size_t)y1 * sw + x1) * 4;

            unsigned char* o = dst.data() + ((size_t)y * dw + x) * 4;

            for (int k = 0; k < 4; ++k)
                o[k] = (unsigned char)((a[k] + b[k] + c[k] + d[k] + 2) >> 2);
        }
    }
}

static void CopyRows(unsigned char* base,
    const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& fp,
    const unsigned char* src,
    unsigned int w, unsigned int h)
{
    for (unsigned int y = 0; y < h; ++y)
        std::memcpy(base + fp.Offset + (size_t)y * fp.Footprint.RowPitch,
            src + (size_t)y * w * 4,
            (size_t)w * 4);
}
// Upload the MIP chain and create the SRV 
// 上传 MIP 链并创建着色器资源视图
bool Texture::initFromRGBA(Core* core, const unsigned char* data,
    unsigned int w, unsigned int h, bool isSRGB)
{
    release();

    if (!core || !data || !w || !h) return false;

    width = w;
    height = h;

    format = isSRGB ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
        : DXGI_FORMAT_R8G8B8A8_UNORM;

    mipLevels = 1;

    for (unsigned int d = std::max(w, h); d > 1; d >>= 1)
        ++mipLevels;

    D3D12_HEAP_PROPERTIES hp = {
        D3D12_HEAP_TYPE_DEFAULT,
        D3D12_CPU_PAGE_PROPERTY_UNKNOWN,
        D3D12_MEMORY_POOL_UNKNOWN,
        1, 1
    };

    D3D12_RESOURCE_DESC td = {
        D3D12_RESOURCE_DIMENSION_TEXTURE2D,
        0,
        w, h,
        1,
        (UINT16)mipLevels,
        format,
        { 1, 0 },
        D3D12_TEXTURE_LAYOUT_UNKNOWN,
        D3D12_RESOURCE_FLAG_NONE
    };

    if (FAILED(core->device->CreateCommittedResource(
        &hp,
        D3D12_HEAP_FLAG_NONE,
        &td,
        D3D12_RESOURCE_STATE_COPY_DEST,
        NULL,
        IID_PPV_ARGS(&tex))))
        return false;

    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps(mipLevels);
    UINT64 totalBytes = 0;

    core->device->GetCopyableFootprints(
        &td, 0, mipLevels, 0,
        fps.data(), NULL, NULL, &totalBytes);

    ID3D12Resource* up = core->createBuffer(
        totalBytes,
        D3D12_HEAP_TYPE_UPLOAD,
        D3D12_RESOURCE_STATE_GENERIC_READ);

    unsigned char* mapped = nullptr;
    D3D12_RANGE rr{ 0, 0 };

    if (!up || FAILED(up->Map(0, &rr, (void**)&mapped)))
    {
        if (up) up->Release();
        release();
        return false;
    }

    CopyRows(mapped, fps[0], data, w, h);

    std::vector<unsigned char> prev, curr;
    unsigned int pw = w, ph = h;
    const unsigned char* ptr = data;

    for (unsigned int m = 1; m < mipLevels; ++m)
    {
        unsigned int cw = std::max(1u, pw >> 1);
        unsigned int ch = std::max(1u, ph >> 1);

        Downsample2x2(ptr, pw, ph, curr, cw, ch);
        CopyRows(mapped, fps[m], curr.data(), cw, ch);

        prev.swap(curr);
        ptr = prev.data();
        pw = cw;
        ph = ch;
    }

    up->Unmap(0, NULL);

    core->resetCommandList();
    auto* cmd = core->getCommandList();

    for (UINT m = 0; m < mipLevels; ++m)
    {
        D3D12_TEXTURE_COPY_LOCATION s = {
            up,
            D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT
        };

        s.PlacedFootprint = fps[m];

        D3D12_TEXTURE_COPY_LOCATION d = {
            tex,
            D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX
        };

        d.SubresourceIndex = m;

        cmd->CopyTextureRegion(&d, 0, 0, 0, &s, NULL);
    }

    Barrier::add(tex,
        D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        cmd);

    core->runCommandList();
    core->flushGraphicsQueue();
    up->Release();

    D3D12_SHADER_RESOURCE_VIEW_DESC srv = {
        format,
        D3D12_SRV_DIMENSION_TEXTURE2D,
        D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
        {}
    };

    srv.Texture2D.MipLevels = mipLevels;

    core->device->CreateShaderResourceView(
        tex, &srv, core->srvHeap.getNextCPUHandle());

    heapOffset = core->srvHeap.used - 1;

    return true;
}

// Decode RGBA pixels and release texture resources 
// 解码 RGBA 像素与释放纹理资源

bool Texture::load(Core* core, const std::string& filename,
    bool isSRGB, std::string* err)
{
    std::string p = Core::resolveAssetPath(filename);

    int w = 0, h = 0, ch = 0;

    unsigned char* px = stbi_load(
        p.c_str(), &w, &h, &ch, 4);

    if (!px || w <= 0 || h <= 0)
    {
        if (err) *err = "stbi_load failed: " + p;
        return false;
    }

    bool ok = initFromRGBA(
        core, px, (unsigned int)w, (unsigned int)h, isSRGB);

    stbi_image_free(px);

    return ok;
}

void Texture::release()
{
    if (tex)
    {
        tex->Release();
        tex = nullptr;
    }

    heapOffset = -1;
    width = height = 0;
    mipLevels = 1;
}


// Create default maps and cache textures by name 
// 创建默认贴图并按名称缓存纹理


bool TextureManager::init(Core* core)
{
    release();

    const unsigned char w[4] = { 255, 255, 255, 255 };
    const unsigned char n[4] = { 128, 128, 255, 255 };
    const unsigned char r[4] = { 150, 0, 255, 255 };

    defaultWhite = std::make_unique<Texture>();
    defaultFlatNormal = std::make_unique<Texture>();
    defaultRMAX = std::make_unique<Texture>();

    return defaultWhite->initFromRGBA(core, w, 1, 1, true) &&
        defaultFlatNormal->initFromRGBA(core, n, 1, 1, false) &&
        defaultRMAX->initFromRGBA(core, r, 1, 1, false);
}

Texture* TextureManager::load(Core* core,
    const std::string& name,
    const std::string& filename,
    bool isSRGB,
    std::string* err)
{
    auto it = textures.find(name);

    if (it != textures.end())
        return it->second.get();

    auto t = std::make_unique<Texture>();

    if (!t->load(core, filename, isSRGB, err))
        return nullptr;

    Texture* ptr = t.get();

    textures[name] = std::move(t);

    return ptr;
}

int TextureManager::find(const std::string& name) const
{
    auto it = textures.find(name);

    return it != textures.end() ? it->second->heapOffset : -1;
}


// Build the material table and release cached textures 
// 建立材质表并释放纹理缓存



Material TextureManager::createMaterial(Core* core,
    Texture* alb,
    Texture* nrm,
    Texture* rmax)
{
    Material mat;

    if (!core || !defaultWhite ||
        core->srvHeap.used + 8 > core->srvHeap.capacity)
        return mat;

    auto push = [&](Texture* t)
        {
            D3D12_SHADER_RESOURCE_VIEW_DESC srv = {
                t->format,
                D3D12_SRV_DIMENSION_TEXTURE2D,
                D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
                {}
            };

            srv.Texture2D.MipLevels = t->mipLevels;

            core->device->CreateShaderResourceView(
                t->tex, &srv, core->srvHeap.getNextCPUHandle());

            return core->srvHeap.used - 1;
        };

    mat.heapOffset = push(alb ? alb : defaultWhite.get());

    push(nrm ? nrm : defaultFlatNormal.get());
    push(rmax ? rmax : defaultRMAX.get());

    for (int s = 3; s < 8; ++s)
        push(defaultWhite.get());

    mat.valid = true;

    return mat;
}

void TextureManager::release()
{
    textures.clear();
    defaultWhite.reset();
    defaultFlatNormal.reset();
    defaultRMAX.reset();
}
