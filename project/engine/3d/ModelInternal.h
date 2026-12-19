#pragma once
#include "Struct.h"
#include "TextureManager.h"
#include <assimp/vector3.h>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <unordered_set>
#include <vector>

struct aiScene;

// Model の実装ファイル（Model.cpp・ModelLoader.cpp・ModelMaterials.cpp・ModelPrimitives.cpp・ModelTangents.cpp・SkinCluster.cpp）の間で共有する補助関数。
// Model を使う側からは読み込まない。
namespace myEngine::modelDetail {

/// @brief 入力の3成分をエンジンのVector3へ変換する。
Vector3 ToVector3(const Vector4& value);
/// @brief 2つの3Dベクトルの差を返す。
Vector3 SubtractVector3(const Vector3& a, const Vector3& b);
/// @brief 2つの3Dベクトルの外積を返す。
Vector3 CrossVector3(const Vector3& a, const Vector3& b);
/// @brief 2つの3Dベクトルの内積を返す。
float DotVector3(const Vector3& a, const Vector3& b);
/// @brief 3Dベクトルの長さを返す。
float LengthVector3(const Vector3& value);
/// @brief ベクトル3を正規化する。
Vector3 NormalizeVector3(const Vector3& value);
/// @brief 3Dベクトルへ指定倍率を掛けて返す。
Vector3 MultiplyVector3(const Vector3& value, float scalar);
/// @brief 2つの3Dベクトルの和を返す。
Vector3 AddVector3(const Vector3& a, const Vector3& b);

/// @brief 頂点位置とUVからモデルの接線を生成する。
void GenerateModelTangents(ModelData& modelData);
/// @brief 材質の指定がない図形に使う、既定の材質を作って返す。
MaterialData MakeDefaultPrimitiveMaterial();
/// @brief 入力を0〜1の範囲に制限して返す。
float Clamp01(float value);
/// @brief ベクトルの最大成分を返す。
float MaxComponent(const Vector3& value);
/// @brief Assimp の向きを、左手系のエンジンの向きへ変換する。
Vector3 ConvertAssimpDirection(const aiVector3D& direction);

/// @brief モデルファイルの中に入っているテクスチャを受け取る関数。使えるように保存できたら true を返す。
using EmbeddedTextureStore =
    std::function<bool(const std::string& textureKey, std::span<const uint8_t> encodedData, TextureManager::TextureColorSpace)>;

/// @brief Assimp で読んだモデルの材質をすべて読み取る。中に入っているテクスチャは storeEmbeddedTexture に渡す。
std::vector<MaterialData> LoadAssimpMaterials(const aiScene& scene, const std::filesystem::path& sourcePath,
                                              const EmbeddedTextureStore& storeEmbeddedTexture);
/// @brief マテリアルの名前などから描画用途を推定する。
MaterialSemantic InferMaterialSemantic(const MaterialData& material);
/// @brief 足りないテクスチャを補い、金属・粗さを1枚にまとめて、GPUへ渡せる形にする。
void PrepareMaterialForGpu(MaterialData& material);
/// @brief 材質のテクスチャを読み込み、番号を入れる。alreadyLoaded にある物は読み直さない。
void LoadMaterialTextures(MaterialData& material, const std::unordered_set<std::string>& alreadyLoaded = {});

/// @brief OBJ形式モデルであるか判定する。
bool IsObjModel(const std::string& filename);

} // namespace myEngine::modelDetail
