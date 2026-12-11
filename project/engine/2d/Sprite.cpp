#include "Sprite.h"

namespace myEngine {

void Sprite::Initialize(SpriteCommon* spriteCommon, const std::string& textureFilePath)
{
    spriteCommon_ = spriteCommon;
    textureFilePath_ = textureFilePath;
    isRenderTexture_ = false;

    CreateBuffers();

    TextureManager::GetInstance()->LoadTexture(textureFilePath_);
    textureIndex_ = TextureManager::GetInstance()->GetTextureIndexByFilePath(textureFilePath_);

    AdjustTextureSize();
}

void Sprite::Initialize(SpriteCommon* spriteCommon, uint32_t srvIndex, SrvManager* srvManager)
{
    spriteCommon_ = spriteCommon;
    textureIndex_ = srvIndex;
    isRenderTexture_ = true;
    srvManager_ = srvManager;

    CreateBuffers();
}

void Sprite::CreateBuffers()
{
    // 頂点4つ分のバッファを作る
    vertexResource_ = texture_.CreateBufferResource(spriteCommon_->GetDxCommon()->GetDevice(), sizeof(VertexData) * 4);

    // リソースの先端のアドレスから使う
    vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
    // 使用するリソースのサイズは頂点6つ分のサイズ
    vertexBufferView_.SizeInBytes = sizeof(VertexData) * 4;
    // 1頂点あたりのサイズ
    vertexBufferView_.StrideInBytes = sizeof(VertexData);

    vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData_));

    // 一枚目の三角形
    vertexData_[0].position = {0.0f, 1.0f, 0.0f, 1.0f}; // 左下
    vertexData_[0].texcoord = {0.0f, 1.0f};
    vertexData_[1].position = {0.0f, 0.0f, 0.0f, 1.0f}; // 左上
    vertexData_[1].texcoord = {0.0f, 0.0f};
    vertexData_[2].position = {1.0f, 1.0f, 0.0f, 1.0f}; // 右下
    vertexData_[2].texcoord = {1.0f, 1.0f};
    // 二枚目の三角形
    vertexData_[3].position = {1.0f, 0.0f, 0.0f, 1.0f}; // 右上
    vertexData_[3].texcoord = {1.0f, 0.0f};

    // Index用の頂点リソースを作る
    indexResource_ = texture_.CreateBufferResource(spriteCommon_->GetDxCommon()->GetDevice(), sizeof(uint32_t) * 6);

    // リソースの先端のアドレスから使う
    indexBufferView_.BufferLocation = indexResource_->GetGPUVirtualAddress();
    // 使用するリソースのサイズは頂点6つ分のサイズ
    indexBufferView_.SizeInBytes = sizeof(uint32_t) * 6;
    // 1頂点あたりのサイズ
    indexBufferView_.Format = DXGI_FORMAT_R32_UINT;

    // インデックスリソースにデータを書きこむ
    indexResource_->Map(0, nullptr, reinterpret_cast<void**>(&indexData_));
    indexData_[0] = 0;
    indexData_[1] = 1;
    indexData_[2] = 2;
    indexData_[3] = 1;
    indexData_[4] = 3;
    indexData_[5] = 2;

    // マテリアル用のリソースを作る。今回はcolor1つ分のサイズを用意する
    materialResource_ = texture_.CreateBufferResource(spriteCommon_->GetDxCommon()->GetDevice(), sizeof(Material));
    // 書き込むためのアドレスを取得
    materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));
    *materialData_ = MakeDefaultMaterial();

    // 変換行列用の定数バッファを作る。スプライトは Object3d.VS を使い、その変換行列には
    // LightWVP も含まれるので、TransformationMatrixWithShadow（256バイト）分を確保する。
    transformationMatrixResource_ =
        texture_.CreateBufferResource(spriteCommon_->GetDxCommon()->GetDevice(), sizeof(TransformationMatrixWithShadow));
    // 書き込むためのアドレスを取得
    transformationMatrixResource_->Map(0, nullptr, reinterpret_cast<void**>(&transformationMatrixData_));
    // 単位行列を書き込んでおく
    transformationMatrixData_->wvp = MakeIdentity4x4();
    transformationMatrixData_->world = MakeIdentity4x4();
    transformationMatrixData_->worldInverseTranspose = MakeIdentity4x4();
    transformationMatrixData_->lightWvp = MakeIdentity4x4();
}

void Sprite::Update()
{
    transform_.translate = {position_.x, position_.y, 0.0f};
    transform_.rotate = {0.0f, 0.0f, rotation_};
    transform_.scale = {size_.x, size_.y, 1.0f};

    float left = 0.0f - anchorPoint_.x;
    float right = 1.0f - anchorPoint_.x;
    float top = 0.0f - anchorPoint_.y;
    float bottom = 1.0f - anchorPoint_.y;

    // 左右反転
    if (isFlipX_) {
        left = -left;
        right = -right;
    }

    // 上下反転
    if (isFlipY_) {
        top = -top;
        bottom = -bottom;
    }

    // 頂点データ更新
    vertexData_[0].position = {left, bottom, 0.0f, 1.0f};
    vertexData_[1].position = {left, top, 0.0f, 1.0f};
    vertexData_[2].position = {right, bottom, 0.0f, 1.0f};
    vertexData_[3].position = {right, top, 0.0f, 1.0f};

    if (!isRenderTexture_) {
        const DirectX::TexMetadata& metaData = TextureManager::GetInstance()->GetMetaData(textureFilePath_);

        float texLeft = textureLeftTop_.x / metaData.width;
        float texRight = (textureLeftTop_.x + textureSize_.x) / metaData.width;
        float texTop = textureLeftTop_.y / metaData.height;
        float texBottom = (textureLeftTop_.y + textureSize_.y) / metaData.height;

        vertexData_[0].texcoord = {texLeft, texBottom};
        vertexData_[1].texcoord = {texLeft, texTop};
        vertexData_[2].texcoord = {texRight, texBottom};
        vertexData_[3].texcoord = {texRight, texTop};
    } else {
        // RenderTexture は全面表示
        vertexData_[0].texcoord = {0.0f, 1.0f};
        vertexData_[1].texcoord = {0.0f, 0.0f};
        vertexData_[2].texcoord = {1.0f, 1.0f};
        vertexData_[3].texcoord = {1.0f, 0.0f};
    }

    // 用のWorldViewProjectionMatrixを作る
    Matrix4x4 worldMatrix = MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);
    Matrix4x4 viewMatrix = MakeIdentity4x4();
    Matrix4x4 projectionMatrix =
        MakeOrthographicMatrix(0.0f, 0.0f, float(WinApp::kClientWidth), float(WinApp::kClientHeight), 0.0f, 100.0f);
    Matrix4x4 worldViewProjectionMatrix = Multiply(worldMatrix, Multiply(viewMatrix, projectionMatrix));
    transformationMatrixData_->wvp = worldViewProjectionMatrix;
    transformationMatrixData_->world = worldMatrix;
    // パラメータからUVTransform用の行列を作成する
    Matrix4x4 uvTransformMatrix = MakeAffineMatrix(uvTransform_.scale, Vector3(0.0f, 0.0f, uvTransform_.rotate.z), uvTransform_.translate);
    materialData_->uvTransform = uvTransformMatrix;
}

void Sprite::Draw()
{
    // スプライトの描画
    spriteCommon_->GetDxCommon()->GetList()->IASetVertexBuffers(0, 1, &vertexBufferView_); //VBVを設定
    spriteCommon_->GetDxCommon()->GetList()->IASetIndexBuffer(&indexBufferView_);          // IBVを設定
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootConstantBufferView(0, materialResource_->GetGPUVirtualAddress());
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootConstantBufferView(1, transformationMatrixResource_->GetGPUVirtualAddress());
    // 共通VSは、ライティングなしのUIでも頂点処理の分岐を選ぶためにマテリアルb2を読む。
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootConstantBufferView(10, materialResource_->GetGPUVirtualAddress());
    D3D12_GPU_DESCRIPTOR_HANDLE srvHandle{};

    if (isRenderTexture_) {
        srvHandle = srvManager_->GetGPUDescriptorHandle(textureIndex_);
    } else {
        srvHandle = TextureManager::GetInstance()->GetSrvHandleGPU(textureFilePath_);
    }

    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(2, srvHandle);
    TextureManager* textureManager = TextureManager::GetInstance();
    const D3D12_GPU_DESCRIPTOR_HANDLE flatNormalSrv =
        textureManager->GetSrvHandleGPU(TextureManager::GetFlatNormalTexturePath(), TextureManager::TextureColorSpace::LinearData);
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(11, flatNormalSrv);
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(12, flatNormalSrv);
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(13, flatNormalSrv);
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(
        14, textureManager->GetSrvHandleGPU(TextureManager::GetBrdfLutTexturePath(), TextureManager::TextureColorSpace::LinearData));
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(
        15, textureManager->GetSrvHandleGPU(TextureManager::GetPbrIrradianceTexturePath(), TextureManager::TextureColorSpace::LinearData));
    spriteCommon_->GetDxCommon()->GetList()->SetGraphicsRootDescriptorTable(
        16, textureManager->GetSrvHandleGPU(TextureManager::GetPbrPrefilteredEnvironmentTexturePath(),
                                            TextureManager::TextureColorSpace::LinearData));
    // 描画!(DrawCall/ドローコール) 。6個のインデックスを使用しで1つのインスタンスを描画。その他は当面0
    spriteCommon_->GetDxCommon()->GetList()->DrawIndexedInstanced(6, 1, 0, 0, 0);
}

void Sprite::SetTexture(const std::string& textureFilePath)
{
    textureFilePath_ = textureFilePath;
    isRenderTexture_ = false;
    TextureManager::GetInstance()->LoadTexture(textureFilePath_);
    textureIndex_ = TextureManager::GetInstance()->GetTextureIndexByFilePath(textureFilePath_);
    AdjustTextureSize();
}

void Sprite::AdjustTextureSize()
{
    const DirectX::TexMetadata& metadata = TextureManager::GetInstance()->GetMetaData(textureFilePath_);
    textureSize_.x = static_cast<float>(metadata.width);
    textureSize_.y = static_cast<float>(metadata.height);
    size_ = textureSize_;
}

void Sprite::SetBlendMode(BlendMode blendMode)
{
    spriteCommon_->PreDraw(blendMode);
}

bool Sprite::IsHovered(const Vector2& mousePos) const
{
    return (mousePos.x >= position_.x && mousePos.x <= position_.x + size_.x && mousePos.y >= position_.y &&
            mousePos.y <= position_.y + size_.y);
}

} // namespace myEngine
