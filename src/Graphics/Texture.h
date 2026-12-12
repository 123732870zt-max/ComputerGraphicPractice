// Texture resource and MIP levels  
// 纹理资源与 MIP 层级
#pragma once
#include "Core/Core.h"
#include <map>
#include <memory>
#include <string>

class Texture
{
public:
    ID3D12Resource* tex = nullptr;
    int heapOffset = -1;
    unsigned int width = 0, height = 0, mipLevels = 1;
    DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    Texture() = default;
    ~Texture() { release(); }
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    bool initFromRGBA(Core* core, const unsigned char* data,
        unsigned int w, unsigned int h, bool isSRGB);

    bool load(Core* core, const std::string& filename,
        bool isSRGB, std::string* outError = nullptr);

    void release();
};


// Material descriptors and texture cache
// 材质描述符与纹理缓存
struct Material
{
    int heapOffset = -1;
    bool valid = false;
};

class TextureManager
{
public:
    std::map<std::string, std::unique_ptr<Texture>> textures;
    std::unique_ptr<Texture> defaultWhite, defaultFlatNormal, defaultRMAX;

    ~TextureManager() { release(); }

    bool init(Core* core);

    Texture* load(Core* core, const std::string& name,
        const std::string& filename, bool isSRGB,
        std::string* outError = nullptr);

    int find(const std::string& name) const;

    Material createMaterial(Core* core, Texture* albedoTex,
        Texture* normalTex = nullptr,
        Texture* rmaxTex = nullptr);

    void release();
};
