#pragma once
#include <string>
#include "DirectXCommon.h"
#include "SrvManager.h"
#include "TextureImage.h"
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <future>
#include <memory>

namespace myEngine {

/// @brief 画像の読み込みとSRVの割り当てを管理し、読み込み済み画像を共有する。
class TextureManager {
public:
    using TextureColorSpace = myEngine::TextureColorSpace;

    /// @brief 共有インスタンスを返す。呼び出し側は取得したポインターをdeleteしない。
    static TextureManager* GetInstance();
    /// @brief 使用する資源と初期状態を用意する。呼び出し側で渡した利用先は、その利用期間中有効に保つ。
    void Initialize(DirectXCommon* dxCommon, SrvManager* srvManager);
    /// @brief 利用終了時の資源と状態を解放する。
    void Finalize();

    /// @brief テクスチャを読み込む。
    void LoadTexture(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB);
    // CPUでのデコードはBackgroundLoaderで行い、登録とアップロードはメインスレッドで行う。
    void PreloadTexture(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB);
    /// @brief 先読み済みのテクスチャを、1回の呼び出しで最大maxUploads枚だけGPUへ登録する。メインスレッドで呼ぶ。
    void PumpPreloads(unsigned maxUploads = 1);
    /// @brief 要求した先読みがすべてGPUへ登録済みかを返す。
    bool ArePreloadsReady() const;
    /// @brief デコード済みの画像を、指定したキーのテクスチャとして登録する。
    void RegisterPreparedTexture(const std::string& key, TextureColorSpace colorSpace, const DirectX::ScratchImage& image);
    /// @brief テクスチャが登録済みかを返す。
    bool Contains(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB) const;
    // GLBなどに埋め込まれたPNG/JPEGを仮想キー付きで直接読み込む。
    bool LoadTextureFromMemory(const std::string& textureKey, const void* data, size_t size,
                               TextureColorSpace colorSpace = TextureColorSpace::SRGB);
    /// @brief 後続の描画で使う描画先・パイプラインを準備する。対応するPostDrawと組にして使う。
    void PreDraw();

    /// @brief ファイルパスからテクスチャの番号を返す。
    uint32_t GetTextureIndexByFilePath(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB);

    /// @brief GPU側のSRVハンドルを返す。
    D3D12_GPU_DESCRIPTOR_HANDLE GetSrvHandleGPU(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB);

    // SRVインデックスの開始番号（0番は ImGui が使う）。
    static constexpr uint32_t kSRVIndexTop = 1;

    // メタデータを取得
    const DirectX::TexMetadata& GetMetaData(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB);

    // SRVインデックスを取得
    uint32_t GetSrvIndex(const std::string& filePath, TextureColorSpace colorSpace = TextureColorSpace::SRGB);

private:
    /// @brief バックグラウンドでデコード中のテクスチャの要求内容と結果を保持する。
    struct PendingTexture {
        std::string path;
        TextureColorSpace colorSpace;
        std::shared_future<std::shared_ptr<DirectX::ScratchImage>> result;
    };

    std::unordered_map<std::string, PendingTexture> pendingTextures_;

    /// @brief 画像のGPUリソース・メタデータ・SRVハンドルをまとめる。
    struct TextureData {
        DirectX::TexMetadata metaData;
        Microsoft::WRL::ComPtr<ID3D12Resource> resource;
        uint32_t srvIndex;
        D3D12_CPU_DESCRIPTOR_HANDLE srvHandleCPU;
        D3D12_GPU_DESCRIPTOR_HANDLE srvHandleGPU;
    };

    /// @brief テクスチャキーを作成して返す。
    static std::string MakeTextureKey(const std::string& filePath, TextureColorSpace colorSpace);
    /// @brief エンジンが始めから持つ画像を登録する。
    void CreateBuiltInTextures();
    /// @brief 画像を GPU へ送り、textureKey の名前で使えるようにする。同じ名前があれば中身を入れ替える。
    void StoreTexture(const std::string& textureKey, const DirectX::ScratchImage& image);

    TextureManager() = default;
    ~TextureManager() = default;
    TextureManager(TextureManager&) = delete;
    TextureManager& operator=(const TextureManager&) = delete;

    // テクスチャデータ
    std::unordered_map<std::string, TextureData> textureDatas_;

    Texture texture_;
    DirectXCommon* dxCommon_ = nullptr;
    SrvManager* srvManager_ = nullptr;
};

} // namespace myEngine
