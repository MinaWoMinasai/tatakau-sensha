#include "ModelInternal.h"
#include "BuiltInTextures.h"
#include "PackedMaterialTexture.h"
#include "ResourcePaths.h"
#include "StringUtils.h"
#include "Utf8Path.h"
#include <assimp/material.h>
#include <assimp/scene.h>
#include <algorithm>
#include <initializer_list>

namespace myEngine::modelDetail {

using ColorSpace = TextureManager::TextureColorSpace;

float Clamp01(float value)
{
    return std::clamp(value, 0.0f, 1.0f);
}

float MaxComponent(const Vector3& value)
{
    return (std::max)((std::max)(value.x, value.y), value.z);
}

Vector3 ConvertAssimpDirection(const aiVector3D& direction)
{
    return {-direction.x, direction.y, direction.z};
}

MaterialSemantic InferMaterialSemantic(const MaterialData& material)
{
    const std::string text = ToLowerAscii(material.materialName + " " + material.textureFilePath + " " + material.normalTextureFilePath +
                                          " " + material.metallicRoughnessTextureFilePath + " " + material.metallicTextureFilePath + " " +
                                          material.roughnessTextureFilePath + " " + material.occlusionTextureFilePath);

    if (material.hasEmissive || ContainsToken(text, "emissive") || ContainsToken(text, "emit")) {
        return MaterialSemantic::Emissive;
    }
    if (ContainsToken(text, "eye") || ContainsToken(text, "iris") || ContainsToken(text, "pupil")) {
        return MaterialSemantic::CharacterEye;
    }
    if (ContainsToken(text, "hair") || ContainsToken(text, "brow") || ContainsToken(text, "lash")) {
        return MaterialSemantic::CharacterHair;
    }
    if (ContainsToken(text, "skin") || ContainsToken(text, "face") || ContainsToken(text, "body") || ContainsToken(text, "hand") ||
        ContainsToken(text, "arm") || ContainsToken(text, "leg") || ContainsToken(text, "head") || ContainsToken(text, "neck") ||
        ContainsToken(text, "mouth") || ContainsToken(text, "lip")) {
        return MaterialSemantic::CharacterSkin;
    }
    if (ContainsToken(text, "cloth") || ContainsToken(text, "clothes") || ContainsToken(text, "dress") || ContainsToken(text, "shirt") ||
        ContainsToken(text, "skirt") || ContainsToken(text, "sleeve") || ContainsToken(text, "uniform") || ContainsToken(text, "wear") ||
        ContainsToken(text, "shoe") || ContainsToken(text, "sock") || ContainsToken(text, "ribbon")) {
        return MaterialSemantic::CharacterCloth;
    }
    if (ContainsToken(text, "glass") || ContainsToken(text, "transparent") || ContainsToken(text, "window") ||
        (material.hasBaseColorFactor && material.baseColorFactor.w < 0.75f)) {
        return MaterialSemantic::Glass;
    }
    if (ContainsToken(text, "metal") || ContainsToken(text, "steel") || ContainsToken(text, "iron") || ContainsToken(text, "gold") ||
        ContainsToken(text, "silver") || ContainsToken(text, "chrome") || material.hasMetallicTexture || material.metallicFactor > 0.65f) {
        return MaterialSemantic::Metal;
    }
    return MaterialSemantic::GenericPbr;
}

namespace {

/// @brief Assimp の材質1つから、テクスチャを探す。
class AssimpTextureFinder {
public:
    AssimpTextureFinder(const aiScene& scene, const aiMaterial& material, const std::filesystem::path& sourcePath,
                        const EmbeddedTextureStore& storeEmbeddedTexture)
        : scene_(scene), material_(material), sourcePath_(sourcePath), storeEmbeddedTexture_(storeEmbeddedTexture)
    {
    }

    /// @brief types の順に探し、最初に見つかったテクスチャのパスを返す。無ければ空。
    std::string Find(std::initializer_list<aiTextureType> types, ColorSpace colorSpace) const
    {
        for (const aiTextureType type : types) {
            aiString texturePath;
            if (material_.GetTexture(type, 0, &texturePath) == AI_SUCCESS) {
                if (std::string resolved = Resolve(texturePath, colorSpace); !resolved.empty()) {
                    return resolved;
                }
            }
        }
        return {};
    }

private:
    std::string Resolve(const aiString& texturePath, ColorSpace colorSpace) const
    {
        if (texturePath.length == 0) {
            return {};
        }
        if (const aiTexture* embedded = scene_.GetEmbeddedTexture(texturePath.C_Str())) {
            return StoreEmbedded(*embedded, texturePath, colorSpace);
        }
        std::filesystem::path resolvedPath = Utf8ToPath(texturePath.C_Str());
        if (!resolvedPath.is_absolute()) {
            resolvedPath = sourcePath_.parent_path() / resolvedPath;
        }
        return PathToUtf8Generic(resolvedPath.lexically_normal());
    }

    std::string StoreEmbedded(const aiTexture& embedded, const aiString& texturePath, ColorSpace colorSpace) const
    {
        // 高さ0は、PNGなどの形のまま入っている印。幅がバイト数になる。
        if (embedded.mHeight != 0 || embedded.mWidth == 0) {
            return {};
        }
        std::string textureKey = PathToUtf8Generic(sourcePath_) + "#embedded/" + texturePath.C_Str();
        if (colorSpace == ColorSpace::LinearData) {
            textureKey += "#linear";
        }
        const std::span encodedData(reinterpret_cast<const uint8_t*>(embedded.pcData), embedded.mWidth);
        return storeEmbeddedTexture_(textureKey, encodedData, colorSpace) ? textureKey : std::string{};
    }

    const aiScene& scene_;
    const aiMaterial& material_;
    const std::filesystem::path& sourcePath_;
    const EmbeddedTextureStore& storeEmbeddedTexture_;
};

/// @brief Assimp基準色を読み取る。
void ReadAssimpBaseColor(const aiMaterial& sourceMaterial, MaterialData& materialData)
{
    aiColor4D color{};
    if (aiGetMaterialColor(&sourceMaterial, AI_MATKEY_BASE_COLOR, &color) == AI_SUCCESS ||
        aiGetMaterialColor(&sourceMaterial, AI_MATKEY_COLOR_DIFFUSE, &color) == AI_SUCCESS) {
        materialData.baseColorFactor = {color.r, color.g, color.b, color.a};
        materialData.hasBaseColorFactor = true;
    }
}

/// @brief Assimpの金属・粗さを読み取る。
void ReadAssimpPbrFactors(const aiMaterial& sourceMaterial, MaterialData& materialData)
{
    float metallic = 0.0f;
    if (sourceMaterial.Get(AI_MATKEY_METALLIC_FACTOR, metallic) == AI_SUCCESS) {
        materialData.metallicFactor = Clamp01(metallic);
        materialData.hasPbrFactors = true;
    }

    float roughness = 0.5f;
    if (sourceMaterial.Get(AI_MATKEY_ROUGHNESS_FACTOR, roughness) == AI_SUCCESS) {
        materialData.roughnessFactor = Clamp01(roughness);
        materialData.hasPbrFactors = true;
    }

    float glossiness = 0.0f;
    if (sourceMaterial.Get(AI_MATKEY_GLOSSINESS_FACTOR, glossiness) == AI_SUCCESS) {
        materialData.roughnessFactor = Clamp01(1.0f - glossiness);
        materialData.hasPbrFactors = true;
    }
}

/// @brief Assimp自己発光を読み取る。
void ReadAssimpEmissive(const aiMaterial& sourceMaterial, MaterialData& materialData)
{
    aiColor4D emissive{};
    if (aiGetMaterialColor(&sourceMaterial, AI_MATKEY_COLOR_EMISSIVE, &emissive) != AI_SUCCESS) {
        return;
    }

    const Vector3 emissiveColor = {emissive.r, emissive.g, emissive.b};
    const float emissiveMax = MaxComponent(emissiveColor);
    if (emissiveMax <= 0.0001f) {
        return;
    }

    float emissiveIntensity = emissiveMax;
    sourceMaterial.Get(AI_MATKEY_EMISSIVE_INTENSITY, emissiveIntensity);

    materialData.emissiveColor = {
        emissiveColor.x / emissiveMax,
        emissiveColor.y / emissiveMax,
        emissiveColor.z / emissiveMax,
    };
    materialData.emissiveIntensity = (std::max)(emissiveIntensity, emissiveMax);
    materialData.hasEmissive = true;
}

/// @brief 金属と粗さのテクスチャを探す。1枚にまとまっていれば、glTF の並び（G=粗さ、B=金属）として使う。
void ReadMetallicRoughnessTextures(const AssimpTextureFinder& textures, MaterialData& materialData)
{
    const std::string metallicTexture = textures.Find({aiTextureType_METALNESS}, ColorSpace::LinearData);
    const std::string roughnessTexture = textures.Find({aiTextureType_DIFFUSE_ROUGHNESS}, ColorSpace::LinearData);
    if (!metallicTexture.empty() && metallicTexture == roughnessTexture) {
        materialData.metallicRoughnessTextureFilePath = metallicTexture;
        materialData.hasMetallicRoughnessTexture = true;
        materialData.hasMetallicTexture = true;
        materialData.hasRoughnessTexture = true;
        materialData.metallicMapChannel = 2.0f;
        materialData.roughnessMapChannel = 1.0f;
        return;
    }
    if (!metallicTexture.empty()) {
        materialData.metallicTextureFilePath = metallicTexture;
        materialData.hasMetallicTexture = true;
        materialData.metallicMapChannel = 0.0f;
    }
    if (!roughnessTexture.empty()) {
        materialData.roughnessTextureFilePath = roughnessTexture;
        materialData.hasRoughnessTexture = true;
        materialData.roughnessMapChannel = 0.0f;
    }
}

/// @brief 材質1つを読み取る。
MaterialData ReadAssimpMaterial(const aiMaterial& sourceMaterial, uint32_t materialIndex, const AssimpTextureFinder& textures)
{
    MaterialData materialData = MakeDefaultPrimitiveMaterial();
    aiString materialName;
    if (sourceMaterial.Get(AI_MATKEY_NAME, materialName) == AI_SUCCESS && materialName.length > 0) {
        materialData.materialName = materialName.C_Str();
    } else {
        materialData.materialName = "material" + std::to_string(materialIndex);
    }

    ReadAssimpBaseColor(sourceMaterial, materialData);
    ReadAssimpPbrFactors(sourceMaterial, materialData);
    ReadAssimpEmissive(sourceMaterial, materialData);

    const std::string baseColorTexture = textures.Find({aiTextureType_BASE_COLOR, aiTextureType_DIFFUSE}, ColorSpace::SRGB);
    if (!baseColorTexture.empty()) {
        materialData.textureFilePath = baseColorTexture;
    }
    const std::string normalTexture =
        textures.Find({aiTextureType_NORMALS, aiTextureType_NORMAL_CAMERA, aiTextureType_HEIGHT}, ColorSpace::LinearData);
    if (!normalTexture.empty()) {
        materialData.normalTextureFilePath = normalTexture;
        materialData.hasNormalTexture = true;
    }
    ReadMetallicRoughnessTextures(textures, materialData);
    const std::string occlusionTexture = textures.Find({aiTextureType_AMBIENT_OCCLUSION}, ColorSpace::LinearData);
    if (!occlusionTexture.empty()) {
        materialData.occlusionTextureFilePath = occlusionTexture;
        materialData.hasOcclusionTexture = true;
        materialData.occlusionMapChannel = 0.0f;
    }

    materialData.semantic = InferMaterialSemantic(materialData);
    materialData.semanticInferred = true;
    return materialData;
}

} // namespace

std::vector<MaterialData> LoadAssimpMaterials(const aiScene& scene, const std::filesystem::path& sourcePath,
                                              const EmbeddedTextureStore& storeEmbeddedTexture)
{
    std::vector<MaterialData> materials;
    materials.reserve((std::max)(scene.mNumMaterials, 1u));
    for (uint32_t materialIndex = 0; materialIndex < scene.mNumMaterials; ++materialIndex) {
        const aiMaterial& sourceMaterial = *scene.mMaterials[materialIndex];
        const AssimpTextureFinder textures(scene, sourceMaterial, sourcePath, storeEmbeddedTexture);
        materials.push_back(ReadAssimpMaterial(sourceMaterial, materialIndex, textures));
    }
    if (materials.empty()) {
        materials.push_back(MakeDefaultPrimitiveMaterial());
    }
    return materials;
}

void PrepareMaterialForGpu(MaterialData& material)
{
    if (material.textureFilePath.empty()) {
        material.textureFilePath = ResourcePaths::DefaultWhiteTexture();
    }

    if (!material.metallicTextureFilePath.empty() || !material.roughnessTextureFilePath.empty()) {
        const std::string packedMaterialPath = CreatePackedMaterialTexture(
            *TextureManager::GetInstance(), {material.metallicTextureFilePath, material.metallicMapChannel, material.metallicFactor},
            {material.roughnessTextureFilePath, material.roughnessMapChannel, material.roughnessFactor},
            {material.occlusionTextureFilePath, material.occlusionMapChannel, material.ambientOcclusionFactor});
        if (!packedMaterialPath.empty()) {
            material.metallicRoughnessTextureFilePath = packedMaterialPath;
            material.hasMetallicRoughnessTexture = material.hasMetallicTexture || material.hasRoughnessTexture;
            material.metallicMapChannel = 2.0f;
            material.roughnessMapChannel = 1.0f;
            if (material.hasOcclusionTexture) {
                material.occlusionTextureFilePath = packedMaterialPath;
                material.occlusionMapChannel = 0.0f;
            }
        }
    }

    if (!material.hasNormalTexture || material.normalTextureFilePath.empty()) {
        material.normalTextureFilePath = builtInTexture::FlatNormalPath();
        material.hasNormalTexture = false;
    }
    if (!material.hasMetallicRoughnessTexture || material.metallicRoughnessTextureFilePath.empty()) {
        material.metallicRoughnessTextureFilePath = builtInTexture::FlatNormalPath();
        material.hasMetallicRoughnessTexture = false;
    }
    if (!material.hasOcclusionTexture || material.occlusionTextureFilePath.empty()) {
        material.occlusionTextureFilePath = builtInTexture::FlatNormalPath();
        material.hasOcclusionTexture = false;
    }
}

void LoadMaterialTextures(MaterialData& material, const std::unordered_set<std::string>& alreadyLoaded)
{
    TextureManager& textureManager = *TextureManager::GetInstance();
    const auto load = [&](const std::string& path, ColorSpace colorSpace) {
        if (!alreadyLoaded.contains(path)) {
            textureManager.LoadTexture(path, colorSpace);
        }
    };
    load(material.textureFilePath, ColorSpace::SRGB);
    if (material.hasNormalTexture) {
        load(material.normalTextureFilePath, ColorSpace::LinearData);
    }
    if (material.hasMetallicRoughnessTexture) {
        load(material.metallicRoughnessTextureFilePath, ColorSpace::LinearData);
    }
    if (material.hasOcclusionTexture) {
        load(material.occlusionTextureFilePath, ColorSpace::LinearData);
    }

    material.textureIndex = textureManager.GetTextureIndexByFilePath(material.textureFilePath);
    material.normalTextureIndex = textureManager.GetTextureIndexByFilePath(material.normalTextureFilePath, ColorSpace::LinearData);
    material.metallicRoughnessTextureIndex =
        textureManager.GetTextureIndexByFilePath(material.metallicRoughnessTextureFilePath, ColorSpace::LinearData);
    material.occlusionTextureIndex = textureManager.GetTextureIndexByFilePath(material.occlusionTextureFilePath, ColorSpace::LinearData);
}

} // namespace myEngine::modelDetail
