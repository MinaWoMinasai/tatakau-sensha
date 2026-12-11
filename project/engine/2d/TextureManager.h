#pragma once
#include <string>
#include "DirectXCommon.h"
#include "SrvManager.h"
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <future>
#include <memory>

namespace myEngine {

/// @brief 画像の読み込みとSRVの割り当てを管理し、読み込み済み画像を共有する。
class TextureManager {
public:
    /// @brief テクスチャをsRGBとして扱うか、リニアなデータとして扱うかを表す。
    enum class TextureColorSpace {
        SRGB,
        LinearData,
    };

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
    /// @brief メモリ上の画像データをデコードし、ミップマップ付きのScratchImageを作る。どのスレッドからでも呼べる。
    static std::shared_ptr<DirectX::ScratchImage> DecodeTextureMemory(const void* data, size_t size, TextureColorSpace colorSpace);
    /// @brief デコード済みの画像を、指定したキーのテクスチャとして登録する。
    void RegisterPreparedTexture(const std::string& key, TextureColorSpace colorSpace, const DirectX::ScratchImage& image);
    /// @brief Blackコースティクステクスチャを生成する。
    void CreateBlackCausticsTexture();
    /// @brief 平面法線テクスチャを生成する。
    void CreateFlatNormalTexture();
    /// @brief BrdfLutテクスチャを生成する。
    void CreateBrdfLutTexture();
    /// @brief PBRIrradianceテクスチャを生成する。
    void CreatePbrIrradianceTexture();
    /// @brief PBRPrefiltered環境テクスチャを生成する。
    void CreatePbrPrefilteredEnvironmentTexture();
    /// @brief PBR環境テクスチャからのキューブマップを生成する。
    bool CreatePbrEnvironmentTexturesFromCubeMap(const std::string& sourceCubePath);
    /// @brief PBR単色色環境テクスチャを生成する。
    bool CreatePbrSolidColorEnvironmentTextures(float red, float green, float blue);
    /// @brief 複数成分を格納したPBR材質テクスチャを生成する。
    std::string CreatePackedPbrMaterialTexture(const std::string& metallicPath, float metallicChannel, const std::string& roughnessPath,
                                               float roughnessChannel, const std::string& occlusionPath, float occlusionChannel,
                                               float metallicFallback, float roughnessFallback, float occlusionFallback);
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
    /// @brief Blackコースティクステクスチャパスを返す。
    static const std::string& GetBlackCausticsTexturePath();
    /// @brief 平面法線テクスチャパスを返す。
    static const std::string& GetFlatNormalTexturePath();
    /// @brief BrdfLutテクスチャパスを返す。
    static const std::string& GetBrdfLutTexturePath();
    /// @brief PBR環境テクスチャパスを返す。
    static const std::string& GetPbrEnvironmentTexturePath();
    /// @brief PBRIrradianceテクスチャパスを返す。
    static const std::string& GetPbrIrradianceTexturePath();
    /// @brief PBRPrefiltered環境テクスチャパスを返す。
    static const std::string& GetPbrPrefilteredEnvironmentTexturePath();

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
    /// @brief 生成した画像をGPUテクスチャとして登録し、参照用の識別子を返す。
    void StoreGeneratedTexture(const std::string& filePath, TextureColorSpace colorSpace, const DirectX::ScratchImage& image);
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
    std::string pbrEnvironmentSourcePath_;
    bool pbrEnvironmentBuilt_ = false;
    bool pbrEnvironmentLoadedFromSource_ = false;
};

} // namespace myEngine
