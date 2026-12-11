#include "SkinCluster.h"
#include "ModelInternal.h"
#include "ResourcePaths.h"
#include "BackgroundLoader.h"
#include "StartupTrace.h"
#include "StringUtils.h"
#include "Utf8Path.h"

#include "Calculation.h"
#include "DirectXCommon.h"
#include "SrvManager.h"
#include "TextureManager.h"
#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace myEngine {

namespace {

/// @brief 姿勢を変換する。
QuaternionTransform ConvertTransform(const aiMatrix4x4& matrix)
{
    aiVector3D scale;
    aiVector3D translate;
    aiQuaternion rotate;
    matrix.Decompose(scale, rotate, translate);
    return {
        {scale.x, scale.y, scale.z},
        NormalizeQuaternion({rotate.x, -rotate.y, -rotate.z, rotate.w}),
        {-translate.x, translate.y, translate.z},
    };
}

/// @brief ノードを読み取る。
SkeletonNode ReadNode(const aiNode& source)
{
    SkeletonNode node;
    node.name = source.mName.C_Str();
    node.transform = ConvertTransform(source.mTransformation);
    node.children.reserve(source.mNumChildren);
    for (uint32_t index = 0; index < source.mNumChildren; ++index) {
        node.children.push_back(ReadNode(*source.mChildren[index]));
    }
    return node;
}

/// @brief 逆行列結合姿勢を変換する。
Matrix4x4 ConvertInverseBindPose(const aiMatrix4x4& sourceOffsetMatrix)
{
    aiMatrix4x4 bindPose = sourceOffsetMatrix;
    bindPose.Inverse();
    const QuaternionTransform transform = ConvertTransform(bindPose);
    return Inverse(MakeAffineMatrix(transform.scale, transform.rotate, transform.translate));
}

/// @brief モデルファイルの中に入っているテクスチャを、後で読めるようにコピーしておく。
modelDetail::EmbeddedTextureStore CopyEmbeddedTexturesTo(SkinningModelAsset& asset)
{
    return [&asset](const std::string& textureKey, std::span<const uint8_t> encodedData, TextureManager::TextureColorSpace colorSpace) {
        const bool alreadyCopied = std::ranges::any_of(asset.embeddedTextures, [&](const auto& texture) {
            return texture.textureKey == textureKey;
        });
        if (!alreadyCopied) {
            asset.embeddedTextures.push_back({
                .textureKey = textureKey,
                .encodedData = {encodedData.begin(), encodedData.end()},
                .linearData = colorSpace == TextureManager::TextureColorSpace::LinearData,
            });
        }
        return true;
    };
}

/// @brief 頂点の関節と重みを利用可能な影響枠へ追加する。
void InsertInfluence(VertexInfluence& influence, float weight, int32_t jointIndex)
{
    for (size_t slot = 0; slot < influence.weights.size(); ++slot) {
        if (influence.weights[slot] == 0.0f) {
            influence.weights[slot] = weight;
            influence.jointIndices[slot] = jointIndex;
            return;
        }
    }
    const auto smallest = std::min_element(influence.weights.begin(), influence.weights.end());
    if (weight > *smallest) {
        const size_t slot = static_cast<size_t>(std::distance(influence.weights.begin(), smallest));
        influence.weights[slot] = weight;
        influence.jointIndices[slot] = jointIndex;
    }
}

} // namespace

SkinningModelAsset SkinningModelLoader::LoadFromFile(const std::string& filePath)
{
    Assimp::Importer importer;
    constexpr unsigned int kImportFlags = aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_GenSmoothNormals |
                                          aiProcess_CalcTangentSpace | aiProcess_LimitBoneWeights | aiProcess_ImproveCacheLocality;
    const aiScene* scene = importer.ReadFile(filePath, kImportFlags);
    if (scene == nullptr || scene->mRootNode == nullptr || scene->mNumMeshes == 0) {
        throw std::runtime_error("Failed to load skinned model: " + filePath + " / " + importer.GetErrorString());
    }

    SkinningModelAsset asset;
    asset.rootNode = ReadNode(*scene->mRootNode);
    const std::filesystem::path sourcePath = Utf8ToPath(filePath);
    asset.modelData.materials = modelDetail::LoadAssimpMaterials(*scene, sourcePath, CopyEmbeddedTexturesTo(asset));

    for (uint32_t meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex) {
        const aiMesh& mesh = *scene->mMeshes[meshIndex];
        const uint32_t vertexOffset = static_cast<uint32_t>(asset.modelData.vertices.size());
        const uint32_t indexStart = static_cast<uint32_t>(asset.modelData.indices.size());
        asset.modelData.vertices.reserve(asset.modelData.vertices.size() + mesh.mNumVertices);
        for (uint32_t vertexIndex = 0; vertexIndex < mesh.mNumVertices; ++vertexIndex) {
            const aiVector3D& position = mesh.mVertices[vertexIndex];
            const aiVector3D normal = mesh.HasNormals() ? mesh.mNormals[vertexIndex] : aiVector3D{};
            const aiVector3D uv = mesh.HasTextureCoords(0) ? mesh.mTextureCoords[0][vertexIndex] : aiVector3D{};
            VertexData vertex{};
            vertex.position = {-position.x, position.y, position.z, 1.0f};
            // AssimpのglTFインポータはVを下原点へ変換して返すため、
            // DirectX/WICの上原点テクスチャへ合わせて元に戻す。
            vertex.texcoord = {uv.x, 1.0f - uv.y};
            vertex.normal = modelDetail::ConvertAssimpDirection(normal);
            if (mesh.HasTangentsAndBitangents()) {
                const Vector3 tangent = modelDetail::ConvertAssimpDirection(mesh.mTangents[vertexIndex]);
                vertex.tangent = {tangent.x, tangent.y, tangent.z, 1.0f};
            }
            asset.modelData.vertices.push_back(vertex);
        }

        for (uint32_t faceIndex = 0; faceIndex < mesh.mNumFaces; ++faceIndex) {
            const aiFace& face = mesh.mFaces[faceIndex];
            if (face.mNumIndices != 3) {
                continue;
            }
            asset.modelData.indices.push_back(vertexOffset + face.mIndices[2]);
            asset.modelData.indices.push_back(vertexOffset + face.mIndices[1]);
            asset.modelData.indices.push_back(vertexOffset + face.mIndices[0]);
        }

        for (uint32_t boneIndex = 0; boneIndex < mesh.mNumBones; ++boneIndex) {
            const aiBone& bone = *mesh.mBones[boneIndex];
            JointWeightData& jointWeight = asset.jointWeights[bone.mName.C_Str()];
            jointWeight.inverseBindPoseMatrix = ConvertInverseBindPose(bone.mOffsetMatrix);
            jointWeight.vertexWeights.reserve(jointWeight.vertexWeights.size() + bone.mNumWeights);
            for (uint32_t weightIndex = 0; weightIndex < bone.mNumWeights; ++weightIndex) {
                const aiVertexWeight& weight = bone.mWeights[weightIndex];
                jointWeight.vertexWeights.push_back({weight.mWeight, vertexOffset + weight.mVertexId});
            }
        }

        const uint32_t indexCount = static_cast<uint32_t>(asset.modelData.indices.size()) - indexStart;
        if (indexCount > 0) {
            SkinningModelAsset::Submesh submesh;
            submesh.indexStart = indexStart;
            submesh.indexCount = indexCount;
            submesh.materialIndex = mesh.mMaterialIndex < asset.modelData.materials.size() ? mesh.mMaterialIndex : 0u;
            if (submesh.materialIndex < asset.modelData.materials.size()) {
                submesh.textureKey = asset.modelData.materials[submesh.materialIndex].textureFilePath;
            } else {
                submesh.textureKey = ResourcePaths::DefaultWhiteTexture();
            }
            if (mesh.mMaterialIndex < scene->mNumMaterials) {
                aiString materialName;
                if (scene->mMaterials[mesh.mMaterialIndex]->Get(AI_MATKEY_NAME, materialName) == AI_SUCCESS) {
                    submesh.materialName = materialName.C_Str();
                }
                int twoSided = 0;
                if (scene->mMaterials[mesh.mMaterialIndex]->Get(AI_MATKEY_TWOSIDED, twoSided) == AI_SUCCESS) {
                    submesh.doubleSided = twoSided != 0;
                }
            }
            asset.modelData.submeshes.push_back({
                indexStart,
                indexCount,
                submesh.materialIndex,
                submesh.materialName,
            });
            asset.submeshes.push_back(std::move(submesh));
        }
    }

    if (asset.submeshes.empty()) {
        SkinningModelAsset::Submesh submesh;
        submesh.indexStart = 0;
        submesh.indexCount = static_cast<uint32_t>(asset.modelData.indices.size());
        submesh.materialIndex = 0;
        submesh.materialName = "default";
        submesh.textureKey =
            asset.modelData.materials.empty() ? ResourcePaths::DefaultWhiteTexture() : asset.modelData.materials.front().textureFilePath;
        asset.submeshes.push_back(submesh);
        asset.modelData.submeshes.push_back({
            submesh.indexStart,
            submesh.indexCount,
            submesh.materialIndex,
            submesh.materialName,
        });
    }
    if (asset.modelData.materials.empty()) {
        asset.modelData.materials.push_back(modelDetail::MakeDefaultPrimitiveMaterial());
    }
    asset.modelData.material = asset.modelData.materials.front();
    modelDetail::GenerateModelTangents(asset.modelData);
    return asset;
}

SkinCluster SkinCluster::Create(const Skeleton& skeleton, const SkinningModelAsset& asset)
{
    SkinCluster cluster;
    cluster.inverseBindPoseMatrices_.assign(skeleton.joints.size(), MakeIdentity4x4());
    cluster.palette_.resize(skeleton.joints.size());
    cluster.influences_.resize(asset.modelData.vertices.size());

    for (const auto& [jointName, jointWeight] : asset.jointWeights) {
        const auto joint = skeleton.jointMap.find(jointName);
        if (joint == skeleton.jointMap.end()) {
            continue;
        }
        const int32_t jointIndex = joint->second;
        cluster.inverseBindPoseMatrices_[jointIndex] = jointWeight.inverseBindPoseMatrix;
        for (const VertexWeightData& vertexWeight : jointWeight.vertexWeights) {
            if (vertexWeight.vertexIndex < cluster.influences_.size() && vertexWeight.weight > 0.0f) {
                InsertInfluence(cluster.influences_[vertexWeight.vertexIndex], vertexWeight.weight, jointIndex);
            }
        }
    }

    for (VertexInfluence& influence : cluster.influences_) {
        float total = 0.0f;
        for (float weight : influence.weights) {
            total += weight;
        }
        if (total > 0.0f) {
            for (float& weight : influence.weights) {
                weight /= total;
                if (weight > 0.0f) {
                    ++cluster.assignedInfluenceCount_;
                }
            }
        } else {
            influence.weights[0] = 1.0f;
            influence.jointIndices[0] = skeleton.root >= 0 ? skeleton.root : 0;
            ++cluster.assignedInfluenceCount_;
        }
    }
    cluster.Update(skeleton);
    return cluster;
}

void SkinnedModel::ReleaseGpuResources()
{
    if (srvManager_ && paletteSrvIndex_ != 0) {
        srvManager_->Free(paletteSrvIndex_);
    }
    paletteSrvIndex_ = 0;
    mappedPalette_ = nullptr;
    paletteResource_.Reset();
    indexResource_.Reset();
    influenceResource_.Reset();
    vertexResource_.Reset();
}

namespace {
using DecodedTexture = std::shared_future<std::shared_ptr<DirectX::ScratchImage>>;

struct PreparedSkinnedAsset {
    std::shared_ptr<const SkinningModelAsset> model;
    std::vector<DecodedTexture> textures; // model->embeddedTexturesと同じ順番。
};

// 形状の読み込み、アニメーションの読み込み、埋め込みテクスチャのデコードは
// 互いに独立した処理なので、別々のファイルスレッドで実行する。
struct PreloadedSkinnedAsset {
    std::shared_future<std::shared_ptr<const PreparedSkinnedAsset>> model;
    std::shared_future<std::vector<Animation>> animations;
};

// メインスレッド専用のキャッシュ。ワーカーは独立して所有するCPU結果を返すだけ。
std::unordered_map<std::string, PreloadedSkinnedAsset> preparedSkinnedAssets;
} // namespace

void SkinnedModel::PreloadAsset(const std::string& filePath)
{
    if (preparedSkinnedAssets.contains(filePath)) {
        return;
    }
    auto& loader = BackgroundLoader::Get();
    PreloadedSkinnedAsset preload;
    preload.model = loader.Submit([filePath]() -> std::shared_ptr<const PreparedSkinnedAsset> {
        StartupTrace::Scope scope("FileThread.SkinnedModel." + filePath);
        auto prepared = std::make_shared<PreparedSkinnedAsset>();
        auto model = std::make_shared<const SkinningModelAsset>(SkinningModelLoader::LoadFromFile(filePath));
        prepared->model = model;
        // ワーカーからの投入は待機しないため、スレッドプールがデッドロックすることはない。
        for (size_t index = 0; index < model->embeddedTextures.size(); ++index) {
            prepared->textures.push_back(BackgroundLoader::Get().Submit([model, index, filePath] {
                StartupTrace::Scope textureScope("FileThread.SkinnedTexture." + filePath);
                const auto& texture = model->embeddedTextures[index];
                return TextureManager::DecodeTextureMemory(texture.encodedData.data(), texture.encodedData.size(),
                                                           texture.linearData ? TextureManager::TextureColorSpace::LinearData
                                                                              : TextureManager::TextureColorSpace::SRGB);
            }));
        }
        return prepared;
    });
    preload.animations = loader.Submit([filePath] {
        StartupTrace::Scope scope("FileThread.SkinnedAnimation." + filePath);
        try {
            return AnimationLoader::LoadAllFromFile(filePath);
        }
        catch (const std::exception&) {
            return std::vector<Animation>{};
        } // 静的なスキンモデルはバインドポーズを使う。
    });
    preparedSkinnedAssets.emplace(filePath, std::move(preload));
}

void SkinnedModel::ClearPreloadedAssets()
{
    preparedSkinnedAssets.clear();
}

void SkinnedModel::Initialize(DirectXCommon* dxCommon, SrvManager* srvManager, const std::string& filePath)
{
    dxCommon_ = dxCommon;
    srvManager_ = srvManager;
    std::shared_ptr<const PreparedSkinnedAsset> prepared;
    std::vector<Animation> preparedAnimations;
    if (auto found = preparedSkinnedAssets.find(filePath); found != preparedSkinnedAssets.end()) {
        StartupTrace::Scope waitScope("SkinnedModel.WaitForFileThread");
        try {
            prepared = found->second.model.get();
            preparedAnimations = found->second.animations.get();
        }
        catch (const std::exception& error) {
            LogWrite().Log("[BackgroundLoader] Skinned model fallback: " + std::string(error.what()) + "\n");
            prepared.reset();
            preparedSkinnedAssets.erase(found);
        }
    }
    asset_ = prepared ? *prepared->model : SkinningModelLoader::LoadFromFile(filePath);
    if (prepared) {
        StartupTrace::Count("SkinnedModels.BackgroundUsed");
    }
    TextureManager::GetInstance()->CreateFlatNormalTexture();
    TextureManager::GetInstance()->CreateBrdfLutTexture();
    TextureManager::GetInstance()->CreatePbrIrradianceTexture();
    TextureManager::GetInstance()->CreatePbrPrefilteredEnvironmentTexture();

    if (asset_.modelData.materials.empty()) {
        asset_.modelData.materials.push_back(asset_.modelData.material);
    }
    for (MaterialData& material : asset_.modelData.materials) {
        material.semantic = modelDetail::InferMaterialSemantic(material);
        material.semanticInferred = true;
        modelDetail::PrepareMaterialForGpu(material);
    }
    asset_.modelData.material = asset_.modelData.materials.front();

    skeleton_ = SkeletonSystem::Create(asset_.rootNode);
    skinCluster_ = SkinCluster::Create(skeleton_, asset_);
    try {
        animations_ = prepared ? std::move(preparedAnimations) : AnimationLoader::LoadAllFromFile(filePath);
        if (animations_.empty()) {
            throw std::runtime_error("No animations; use BindPose");
        }
        currentAnimationIndex_ = 0;
        animationPlayer_.SetAnimation(&animations_[currentAnimationIndex_]);
    }
    catch (const std::exception&) {
        // 骨格付き静止モデルもSkinnedModelで確認できるよう、
        // アニメーションがない場合はバインドポーズを維持する空クリップを使う。
        Animation bindPose;
        bindPose.name = "BindPose";
        bindPose.duration = 0.0f;
        animations_.push_back(std::move(bindPose));
        currentAnimationIndex_ = 0;
        animationPlayer_.SetAnimation(&animations_[currentAnimationIndex_]);
        animationPlayer_.SetPlaying(false);
    }

    std::unordered_set<std::string> embeddedTextureKeys;
    std::unordered_set<std::string> failedEmbeddedTextureKeys;
    size_t preparedTextureIndex = 0;
    for (const SkinningModelAsset::EmbeddedTexture& embedded : asset_.embeddedTextures) {
        const TextureManager::TextureColorSpace colorSpace =
            embedded.linearData ? TextureManager::TextureColorSpace::LinearData : TextureManager::TextureColorSpace::SRGB;
        std::shared_ptr<DirectX::ScratchImage> image;
        if (prepared && preparedTextureIndex < prepared->textures.size()) {
            try {
                image = prepared->textures[preparedTextureIndex].get();
            }
            catch (const std::exception&) {
            } // 下で同期的にデコードし直す。
        }
        ++preparedTextureIndex;
        bool loaded = false;
        if (image) {
            TextureManager::GetInstance()->RegisterPreparedTexture(embedded.textureKey, colorSpace, *image);
            loaded = true;
        } else {
            loaded = TextureManager::GetInstance()->LoadTextureFromMemory(embedded.textureKey, embedded.encodedData.data(),
                                                                          embedded.encodedData.size(), colorSpace);
        }
        if (loaded) {
            embeddedTextureKeys.insert(embedded.textureKey);
        } else {
            failedEmbeddedTextureKeys.insert(embedded.textureKey);
        }
    }

    for (MaterialData& material : asset_.modelData.materials) {
        if (failedEmbeddedTextureKeys.contains(material.textureFilePath)) {
            material.textureFilePath = ResourcePaths::DefaultWhiteTexture();
            material.hasBaseColorFactor = true;
        }
        if (failedEmbeddedTextureKeys.contains(material.normalTextureFilePath)) {
            material.normalTextureFilePath = TextureManager::GetFlatNormalTexturePath();
            material.hasNormalTexture = false;
        }
        if (failedEmbeddedTextureKeys.contains(material.metallicRoughnessTextureFilePath)) {
            material.metallicRoughnessTextureFilePath = TextureManager::GetFlatNormalTexturePath();
            material.hasMetallicRoughnessTexture = false;
            material.hasMetallicTexture = false;
            material.hasRoughnessTexture = false;
        }
        if (failedEmbeddedTextureKeys.contains(material.occlusionTextureFilePath)) {
            material.occlusionTextureFilePath = TextureManager::GetFlatNormalTexturePath();
            material.hasOcclusionTexture = false;
        }

        modelDetail::LoadMaterialTextures(material, embeddedTextureKeys);
    }
    asset_.modelData.material = asset_.modelData.materials.front();

    for (SkinningModelAsset::Submesh& submesh : asset_.submeshes) {
        const uint32_t materialIndex = submesh.materialIndex < asset_.modelData.materials.size() ? submesh.materialIndex : 0u;
        submesh.textureKey = asset_.modelData.materials[materialIndex].textureFilePath;
    }

    const size_t vertexBytes = sizeof(VertexData) * asset_.modelData.vertices.size();
    vertexResource_ = dxCommon_->CreateBufferResource(vertexBytes);
    VertexData* mappedVertices = nullptr;
    vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&mappedVertices));
    std::memcpy(mappedVertices, asset_.modelData.vertices.data(), vertexBytes);
    vertexBufferViews_[0].BufferLocation = vertexResource_->GetGPUVirtualAddress();
    vertexBufferViews_[0].SizeInBytes = static_cast<UINT>(vertexBytes);
    vertexBufferViews_[0].StrideInBytes = sizeof(VertexData);

    const size_t influenceBytes = sizeof(VertexInfluence) * skinCluster_.GetInfluences().size();
    influenceResource_ = dxCommon_->CreateBufferResource(influenceBytes);
    VertexInfluence* mappedInfluences = nullptr;
    influenceResource_->Map(0, nullptr, reinterpret_cast<void**>(&mappedInfluences));
    std::memcpy(mappedInfluences, skinCluster_.GetInfluences().data(), influenceBytes);
    vertexBufferViews_[1].BufferLocation = influenceResource_->GetGPUVirtualAddress();
    vertexBufferViews_[1].SizeInBytes = static_cast<UINT>(influenceBytes);
    vertexBufferViews_[1].StrideInBytes = sizeof(VertexInfluence);

    const size_t indexBytes = sizeof(uint32_t) * asset_.modelData.indices.size();
    indexResource_ = dxCommon_->CreateBufferResource(indexBytes);
    uint32_t* mappedIndices = nullptr;
    indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&mappedIndices));
    std::memcpy(mappedIndices, asset_.modelData.indices.data(), indexBytes);
    indexBufferView_.BufferLocation = indexResource_->GetGPUVirtualAddress();
    indexBufferView_.SizeInBytes = static_cast<UINT>(indexBytes);
    indexBufferView_.Format = DXGI_FORMAT_R32_UINT;

    const size_t paletteBytes = sizeof(SkinningPaletteEntry) * skinCluster_.GetPalette().size();
    paletteResource_ = dxCommon_->CreateBufferResource(paletteBytes);
    paletteResource_->Map(0, nullptr, reinterpret_cast<void**>(&mappedPalette_));
    std::memcpy(mappedPalette_, skinCluster_.GetPalette().data(), paletteBytes);
    paletteSrvIndex_ = srvManager_->Allocate();
    srvManager_->CreateSRVforStructuredBuffer(paletteSrvIndex_, paletteResource_.Get(), static_cast<UINT>(skinCluster_.GetPalette().size()),
                                              sizeof(SkinningPaletteEntry));
}

bool SkinnedModel::SetAnimation(const std::string& name, bool restart)
{
    for (size_t index = 0; index < animations_.size(); ++index) {
        if (animations_[index].name == name) {
            return SetAnimation(index, restart);
        }
    }
    return false;
}

bool SkinnedModel::SetAnimation(size_t index, bool restart)
{
    if (index >= animations_.size()) {
        return false;
    }
    if (index == currentAnimationIndex_ && animationPlayer_.GetAnimation() != nullptr && !restart) {
        return true;
    }
    currentAnimationIndex_ = index;
    animationPlayer_.SetAnimation(&animations_[currentAnimationIndex_], restart);
    if (animationPaused_) {
        animationPlayer_.SetPlaying(false);
    }
    animationTransitionActive_ = false;
    return true;
}

bool SkinnedModel::RegisterAnimations(std::vector<Animation> animations, std::string* error)
{
    auto fail = [error](const std::string& message) {
        if (error) {
            *error = message;
        }
        return false;
    };
    if (skeleton_.joints.empty() || animations_.empty()) {
        return fail("Initialize the model before registering clips.");
    }
    if (animations.empty()) {
        return fail("No animation clips supplied.");
    }
    std::unordered_set<std::string> names;
    for (const auto& clip : animations_) {
        names.insert(clip.name);
    }
    for (const auto& clip : animations) {
        if (clip.name.find_first_not_of(" \t\r\n") == std::string::npos || !names.insert(clip.name).second) {
            return fail("Empty or duplicate animation name: " + clip.name);
        }
        if (!std::isfinite(clip.duration) || clip.duration < 0.0f) {
            return fail("Invalid animation duration: " + clip.name);
        }
        for (const auto& [jointName, node] : clip.nodeAnimations) {
            if (!skeleton_.jointMap.contains(jointName)) {
                return fail("Missing animation joint: " + jointName);
            }
            auto validCurve = [&clip](const auto& curve, auto validValue) {
                float previous = -1.0f;
                for (const auto& key : curve.keyframes) {
                    if (!std::isfinite(key.time) || key.time < 0.0f || key.time > clip.duration || key.time <= previous ||
                        !validValue(key.value)) {
                        return false;
                    }
                    previous = key.time;
                }
                return true;
            };
            auto vectorFinite = [](const Vector3& v) {
                return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
            };
            auto quaternionValid = [](const Quaternion& q) {
                return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w) &&
                       std::abs(DotQuaternion(q, q) - 1.0f) <= 0.001f;
            };
            if (!validCurve(node.translate, vectorFinite) || !validCurve(node.scale, vectorFinite) ||
                !validCurve(node.rotate, quaternionValid)) {
                return fail("Invalid animation keys: " + clip.name + " / " + jointName);
            }
        }
    }
    // 失敗する可能性のあるコピー・追加を既存vectorから分離する。再配置中にPlayerを使わない。
    auto combined = animations_;
    combined.reserve(combined.size() + animations.size());
    for (auto& clip : animations) {
        combined.push_back(std::move(clip));
    }
    animations_.swap(combined);
    animationPlayer_.SetAnimation(&animations_[currentAnimationIndex_], false);
    if (error) {
        error->clear();
    }
    return true;
}

void SkinnedModel::SetAnimationPlaying(bool playing)
{
    animationPaused_ = !playing;
    animationPlayer_.SetPlaying(playing);
}

void SkinnedModel::SeekCurrentAnimation(float time)
{
    if (!std::isfinite(time)) {
        throw std::invalid_argument("Animation seek time must be finite.");
    }
    animationPlayer_.Seek(time);
    animationTransitionActive_ = false;
}

SkinnedModel::AnimationPlaybackState SkinnedModel::CaptureAnimationPlaybackState() const
{
    return {currentAnimationIndex_,       animationPlayer_.GetTime(), animationPlayer_.GetPlaybackSpeed(), animationPlayer_.IsPlaying(),
            animationPlayer_.IsLooping(), animationPaused_,           animationTransitionStartPose_,       animationTransitionDuration_,
            animationTransitionElapsed_,  animationTransitionActive_};
}

bool SkinnedModel::RestoreAnimationPlaybackState(const AnimationPlaybackState& state)
{
    if (state.animationIndex >= animations_.size() || !std::isfinite(state.time) || state.time < 0.0f ||
        state.time > animations_[state.animationIndex].duration || !std::isfinite(state.speed) || state.speed < 0.0f ||
        !std::isfinite(state.transitionDuration) || state.transitionDuration < 0.0f || !std::isfinite(state.transitionElapsed) ||
        state.transitionElapsed < 0.0f ||
        (state.transitionActive && (state.transitionDuration <= 0.0f || state.transitionElapsed > state.transitionDuration ||
                                    state.transitionStartPose.size() != skeleton_.joints.size()))) {
        return false;
    }
    for (const auto& pose : state.transitionStartPose) {
        const auto& q = pose.rotate;
        const float lengthSquared = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        if (!std::isfinite(lengthSquared) || std::abs(lengthSquared - 1.0f) > 0.001f || !std::isfinite(pose.translate.x) ||
            !std::isfinite(pose.translate.y) || !std::isfinite(pose.translate.z) || !std::isfinite(pose.scale.x) ||
            !std::isfinite(pose.scale.y) || !std::isfinite(pose.scale.z)) {
            return false;
        }
    }
    // 再生状態を変更する前に確保する。確保に失敗しても元の状態が保たれる。
    auto pose = state.transitionStartPose;
    currentAnimationIndex_ = state.animationIndex;
    animationPlayer_.SetAnimation(&animations_[currentAnimationIndex_], true);
    animationPlayer_.SetLoop(state.loop);
    animationPlayer_.Seek(state.time);
    animationPlayer_.SetPlaybackSpeed(state.speed);
    animationPlayer_.SetPlaying(state.playing);
    animationPaused_ = state.paused;
    animationTransitionStartPose_ = std::move(pose);
    animationTransitionDuration_ = state.transitionDuration;
    animationTransitionElapsed_ = state.transitionElapsed;
    animationTransitionActive_ = state.transitionActive;
    return true;
}

bool SkinnedModel::TransitionToAnimation(const std::string& name, float duration, bool synchronizeNormalizedTime)
{
    for (size_t index = 0; index < animations_.size(); ++index) {
        if (animations_[index].name == name) {
            return TransitionToAnimation(index, duration, synchronizeNormalizedTime);
        }
    }
    return false;
}

bool SkinnedModel::TransitionToAnimation(size_t index, float duration, bool synchronizeNormalizedTime)
{
    if (index >= animations_.size()) {
        return false;
    }
    if (index == currentAnimationIndex_) {
        return true;
    }
    if (duration <= 0.0f || animationPlayer_.GetAnimation() == nullptr) {
        return SetAnimation(index, true);
    }

    animationTransitionStartPose_.clear();
    animationTransitionStartPose_.reserve(skeleton_.joints.size());
    for (const Joint& joint : skeleton_.joints) {
        animationTransitionStartPose_.push_back(joint.transform);
    }
    float normalizedTime = 0.0f;
    if (synchronizeNormalizedTime && animationPlayer_.GetAnimation() != nullptr) {
        const float previousDuration = animationPlayer_.GetAnimation()->duration;
        if (previousDuration > 0.0f) {
            normalizedTime = animationPlayer_.GetTime() / previousDuration;
        }
    }

    currentAnimationIndex_ = index;
    animationPlayer_.SetAnimation(&animations_[currentAnimationIndex_], true);
    if (animationPaused_) {
        animationPlayer_.SetPlaying(false);
    }
    if (synchronizeNormalizedTime && animations_[currentAnimationIndex_].duration > 0.0f) {
        animationPlayer_.Seek(normalizedTime * animations_[currentAnimationIndex_].duration);
    }
    animationTransitionDuration_ = duration;
    animationTransitionElapsed_ = 0.0f;
    animationTransitionActive_ = true;
    return true;
}

void SkinnedModel::Update(float deltaTime)
{
    // 非ループの自然終了と明示的なPauseを分け、Pauseだけがブレンドも凍結する。
    if (animationPaused_ || !std::isfinite(deltaTime) || deltaTime < 0.0f) {
        deltaTime = 0.0f;
    }
    if (animationTransitionActive_) {
        animationPlayer_.Update(deltaTime);
        animationTransitionElapsed_ += deltaTime;
        const float linearT = (std::clamp)(animationTransitionElapsed_ / animationTransitionDuration_, 0.0f, 1.0f);
        const float smoothT = linearT * linearT * (3.0f - 2.0f * linearT);
        SkeletonSystem::ApplyAnimationBlendFromPose(skeleton_, animationTransitionStartPose_, animationPlayer_, smoothT);
        if (linearT >= 1.0f) {
            animationTransitionActive_ = false;
        }
    } else {
        animationPlayer_.Update(deltaTime);
        SkeletonSystem::ApplyAnimation(skeleton_, animationPlayer_);
    }
    skinCluster_.Update(skeleton_);
    std::memcpy(mappedPalette_, skinCluster_.GetPalette().data(), sizeof(SkinningPaletteEntry) * skinCluster_.GetPalette().size());
}

void SkinnedModel::UpdateBlended(float deltaTime, AnimationPlayer& animationA, AnimationPlayer& animationB, float blendFactor)
{
    // 補間中だけでなく両方を常時進めておくことで、切替時に時間が飛ばない。
    animationA.Update(deltaTime);
    animationB.Update(deltaTime);
    SkeletonSystem::ApplyAnimationBlend(skeleton_, animationA, animationB, blendFactor);
    skinCluster_.Update(skeleton_);
    std::memcpy(mappedPalette_, skinCluster_.GetPalette().data(), sizeof(SkinningPaletteEntry) * skinCluster_.GetPalette().size());
}

void SkinnedModel::BindGeometry() const
{
    assert(dxCommon_ != nullptr);
    assert(vertexResource_ != nullptr && influenceResource_ != nullptr && indexResource_ != nullptr);
    auto commandList = dxCommon_->GetList();
    commandList->IASetVertexBuffers(0, 2, vertexBufferViews_);
    commandList->IASetIndexBuffer(&indexBufferView_);
}

void SkinnedModel::BindSkinningPalette(uint32_t rootParameterIndex) const
{
    assert(srvManager_ != nullptr && paletteResource_ != nullptr);
    srvManager_->SetGraphicsRootDescriptorTable(rootParameterIndex, paletteSrvIndex_);
}

void SkinnedModel::DrawSubmesh(size_t index) const
{
    const SkinningModelAsset::Submesh& submesh = GetSubmesh(index);
    assert(dxCommon_ != nullptr);
    dxCommon_->GetList()->DrawIndexedInstanced(submesh.indexCount, 1, submesh.indexStart, 0, 0);
}

void SkinnedModel::Draw(const std::vector<D3D12_GPU_VIRTUAL_ADDRESS>& materialCbvAddresses)
{
    auto commandList = dxCommon_->GetList();
    BindGeometry();
    BindSkinningPalette(9);
    for (size_t submeshIndex = 0; submeshIndex < GetSubmeshCount(); ++submeshIndex) {
        const SkinningModelAsset::Submesh& submesh = GetSubmesh(submeshIndex);
        const uint32_t materialIndex = submesh.materialIndex < asset_.modelData.materials.size() ? submesh.materialIndex : 0u;
        const MaterialData& material =
            asset_.modelData.materials.empty() ? asset_.modelData.material : asset_.modelData.materials[materialIndex];

        auto& pso = submesh.doubleSided ? dxCommon_->GetPipeline(PipelineId::SkinningDoubleSidedHdr) : dxCommon_->GetPipeline(PipelineId::SkinningHdr);
        commandList->SetPipelineState(pso.graphicsState.Get());
        if (materialIndex < materialCbvAddresses.size() && materialCbvAddresses[materialIndex] != 0) {
            commandList->SetGraphicsRootConstantBufferView(0, materialCbvAddresses[materialIndex]);
            commandList->SetGraphicsRootConstantBufferView(10, materialCbvAddresses[materialIndex]);
        }
        commandList->SetGraphicsRootDescriptorTable(2, TextureManager::GetInstance()->GetSrvHandleGPU(material.textureFilePath));
        commandList->SetGraphicsRootDescriptorTable(11, TextureManager::GetInstance()->GetSrvHandleGPU(
                                                            material.normalTextureFilePath, TextureManager::TextureColorSpace::LinearData));
        commandList->SetGraphicsRootDescriptorTable(
            12, TextureManager::GetInstance()->GetSrvHandleGPU(material.metallicRoughnessTextureFilePath,
                                                               TextureManager::TextureColorSpace::LinearData));
        commandList->SetGraphicsRootDescriptorTable(
            13, TextureManager::GetInstance()->GetSrvHandleGPU(material.occlusionTextureFilePath,
                                                               TextureManager::TextureColorSpace::LinearData));
        commandList->SetGraphicsRootDescriptorTable(
            14, TextureManager::GetInstance()->GetSrvHandleGPU(TextureManager::GetBrdfLutTexturePath(),
                                                               TextureManager::TextureColorSpace::LinearData));
        commandList->SetGraphicsRootDescriptorTable(
            15, TextureManager::GetInstance()->GetSrvHandleGPU(TextureManager::GetPbrIrradianceTexturePath(),
                                                               TextureManager::TextureColorSpace::LinearData));
        commandList->SetGraphicsRootDescriptorTable(
            16, TextureManager::GetInstance()->GetSrvHandleGPU(TextureManager::GetPbrPrefilteredEnvironmentTexturePath(),
                                                               TextureManager::TextureColorSpace::LinearData));
        DrawSubmesh(submeshIndex);
    }
}

void SkinnedModel::DrawShadow()
{
    auto commandList = dxCommon_->GetList();
    BindGeometry();
    BindSkinningPalette(1);
    commandList->DrawIndexedInstanced(static_cast<UINT>(asset_.modelData.indices.size()), 1, 0, 0, 0);
}

void SkinCluster::Update(const Skeleton& skeleton)
{
    assert(skeleton.joints.size() == inverseBindPoseMatrices_.size());
    for (size_t jointIndex = 0; jointIndex < skeleton.joints.size(); ++jointIndex) {
        const Matrix4x4 skinningMatrix = Multiply(inverseBindPoseMatrices_[jointIndex], skeleton.joints[jointIndex].skeletonSpaceMatrix);
        palette_[jointIndex].skeletonSpaceMatrix = skinningMatrix;
        palette_[jointIndex].skeletonSpaceInverseTransposeMatrix = Transpose(Inverse(skinningMatrix));
    }
}

} // namespace myEngine
