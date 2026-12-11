#include "Fade.h"
#include "FixedTimestep.h"
#include <algorithm>

void Fade::Initialize()
{
    sprite_ = std::make_unique<myEngine::Sprite>();
    sprite_->Initialize(myEngine::SpriteCommon::GetInstance(), "resources/fade.png");
}

void Fade::Update()
{
    sprite_->Update();

    //フェード状態による分岐
    switch (status_) {
    case Status::None:

        break;
    case Status::FadeIn:
        // 1フレーム分の秒数をカウントアップ
        counter_ += myEngine::kFixedStepSeconds;
        // フェード継続時間に達したら打ち止め
        if (counter_ >= duration_) {
            counter_ = duration_;
        }
        // 0.0fから1.0fの間で、経過時間がフェード継続時間に近づくほどアルファ値を大きくする
        sprite_->SetColor(myEngine::Vector4(1.0f, 1.0f, 1.0f, std::clamp(1.0f - counter_ / duration_, 0.0f, 1.0f)));

        break;
    case Status::FadeOut:
        // 1フレーム分の秒数をカウントアップ
        counter_ += myEngine::kFixedStepSeconds;
        // フェード継続時間に達したら打ち止め
        if (counter_ >= duration_) {
            counter_ = duration_;
        }
        // 0.0fから1.0fの間で、経過時間がフェード継続時間に近づくほどアルファ値を大きくする
        sprite_->SetColor(myEngine::Vector4(1.0f, 1.0f, 1.0f, std::clamp(counter_ / duration_, 0.0f, 1.0f)));
        break;
    }
}

void Fade::Draw()
{
    if (status_ == Status::None) {
        return;
    }
    sprite_->Draw();
}

// 02_13 18枚目 フェード開始
void Fade::Start(Status status, float duration)
{
    status_ = status;
    duration_ = duration;
    counter_ = 0.0f;
}

// 02_13 24枚目 フェード停止
void Fade::Stop()
{
    status_ = Status::None;
}

// 02_13 26枚目 フェード終了判定
bool Fade::IsFinished() const
{
    // フェード状態による分岐
    switch (status_) {
    case Status::FadeIn:
    case Status::FadeOut:

        // 1行バージョン 3項演算子
        return (counter_ >= duration_) ? true : false;
    }

    return true;
}