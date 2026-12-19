#include "game/ui/session/HeroSelectScreen.h"
#include "game/run/SurvivorAbilityInfo.h"
#include "game/run/SurvivorTraitInfo.h"
#include "game/ui/session/TankOutline.h"
#include <algorithm>
#include <cmath>

namespace gameplay {
namespace {
using Color = myEngine::Vector4;
// 左の枠：左上・大きさ・すき間・横に並べる数。
constexpr float kGridLeft = 76.8f, kGridTop = 168.0f, kCellWidth = 94.0f, kCellHeight = 86.0f, kGap = 10.0f;
constexpr size_t kColumns = 5;
// 右の説明の板。
constexpr float kPanelLeft = 650.0f, kPanelTop = 110.0f, kPanelWidth = 560.0f, kPanelHeight = 500.0f;
constexpr float kLockSeconds = 0.12f;
constexpr float kUp = -myEngine::kHalfPi;

myEngine::Vector2 CellOrigin(size_t index)
{
    return {kGridLeft + static_cast<float>(index % kColumns) * (kCellWidth + kGap), kGridTop + static_cast<float>(index / kColumns) * (kCellHeight + kGap)};
}
/// @brief 画面の色を、足して描く光の量にする。
Color Light(const Color& color, float strength)
{
    const auto convert = [&](float v) {
        return std::pow((std::max)(0.0f, v), 2.0f) * strength;
    };
    return {convert(color.x), convert(color.y), convert(color.z), 1.0f};
}
void Frame(NeonMenuKit& kit, float left, float top, float line, const Color& core, const Color& glow, float strength)
{
    const myEngine::Vector2 a{left, top}, b{left + kCellWidth, top}, c{left + kCellWidth, top + kCellHeight}, d{left, top + kCellHeight};
    kit.Tube(a, b, line, core, glow, strength, 14.0f);
    kit.Tube(b, c, line, core, glow, strength, 14.0f);
    kit.Tube(c, d, line, core, glow, strength, 14.0f);
    kit.Tube(d, a, line, core, glow, strength, 14.0f);
}
} // namespace

void HeroSelectScreen::Preload(NeonMenuKit& kit)
{
    for (size_t i = 0; i < static_cast<size_t>(survivor::AbilityKind::Count); ++i) {
        kit.Batch().Preload(std::string("resources/endless_ui/") + survivor::GetAbilityInfo(static_cast<survivor::AbilityKind>(i)).icon + ".png");
    }
}

void HeroSelectScreen::Open(std::vector<survivor::HeroDefinition> heroes, const std::string& selected, const Color& commonColor)
{
    heroes_ = std::move(heroes);
    commonColor_ = commonColor;
    selected_ = static_cast<size_t>((std::max)(0, survivor::FindHero(heroes_, selected)));
    age_ = 0.0f;
    open_ = !heroes_.empty();
}

Color HeroSelectScreen::ColorOf(const survivor::HeroDefinition& hero) const
{
    return hero.look.HasColor() ? Color{hero.look.color[0], hero.look.color[1], hero.look.color[2], 1.0f} : commonColor_;
}

HeroSelectScreen::Result HeroSelectScreen::Update(float dt, const MenuInput& input)
{
    age_ += dt;
    if (input.back) {
        open_ = false;
        return Result::Back;
    }
    const size_t count = heroes_.size();
    if (input.left) {
        selected_ = (selected_ + count - 1) % count;
    }
    if (input.right) {
        selected_ = (selected_ + 1) % count;
    }
    if (input.up && selected_ >= kColumns) {
        selected_ -= kColumns;
    }
    if (input.down && selected_ + kColumns < count) {
        selected_ += kColumns;
    }
    bool hover = false;
    for (size_t i = 0; i < count; ++i) {
        const myEngine::Vector2 at = CellOrigin(i);
        if (input.mouse.x < at.x || input.mouse.x > at.x + kCellWidth || input.mouse.y < at.y || input.mouse.y > at.y + kCellHeight) {
            continue;
        }
        // マウスを動かしたときだけ、合わせた機体を選ぶ（NeonMenu と同じ）。
        if (input.mouseMoved || input.click) {
            selected_ = i;
        }
        hover = true;
    }
    return age_ >= kLockSeconds && (input.confirm || (input.click && hover)) ? Result::Picked : Result::None;
}

void HeroSelectScreen::Queue(NeonMenuKit& kit) const
{
    // 後ろの戦いは、ほとんど見えない濃さまで暗くする（文字を読む画面なので）。
    kit.Rect(0.0f, 0.0f, 1280.0f, 720.0f, myEngine::WithAlpha(menucolor::kVoid, 0.97f));
    kit.Text("機体をえらぶ", 30.0f, kGridLeft, kGridTop - 40.0f, 0.0f, menucolor::kInk);
    for (size_t i = 0; i < heroes_.size(); ++i) {
        const bool on = i == selected_;
        const myEngine::Vector2 at = CellOrigin(i);
        const Color color = ColorOf(heroes_[i]);
        kit.Rect(at.x, at.y, kCellWidth, kCellHeight, myEngine::WithAlpha(menucolor::kVoid, 0.86f));
        const Color line{0.165f, 0.184f, 0.227f, 1.0f};
        Frame(kit, at.x, at.y, on ? 3.0f : 1.5f, on ? menucolor::Core(color, 0.7f) : line, color, on ? 0.7f : 0.0f);
        QueueTankOutline(kit.Batch(), heroes_[i].look.shape, {at.x + kCellWidth * 0.5f, at.y + kCellHeight * 0.5f}, 24.0f, kUp, kUp,
                         Light(color, on ? 1.0f : 0.45f));
    }

    const survivor::HeroDefinition& hero = heroes_[selected_];
    const Color color = ColorOf(hero);
    kit.Rect(kPanelLeft, kPanelTop, kPanelWidth, kPanelHeight, myEngine::WithAlpha(menucolor::kVoid, 0.9f));
    kit.Tube({kPanelLeft, kPanelTop + 4.0f}, {kPanelLeft, kPanelTop + kPanelHeight - 4.0f}, 3.0f, menucolor::Core(color, 0.6f), color, 0.6f, 14.0f);
    // 機体：砲塔をゆっくり振って、狙う向きへ回る部分が分かるようにする。
    const float hull = kUp + 0.35f;
    QueueTankOutline(kit.Batch(), hero.look.shape, {kPanelLeft + 130.0f, kPanelTop + 120.0f}, 66.0f, hull, hull + 0.45f * std::sin(age_ * 1.1f),
                     Light(color, 1.0f));
    const float nameLeft = kPanelLeft + 258.0f;
    kit.Text(hero.name, 40.0f, nameLeft, kPanelTop + 92.0f, 0.0f, menucolor::kWhite);
    const float label = kit.Text("HP", 18.0f, nameLeft, kPanelTop + 142.0f, 0.0f, menucolor::kDim);
    kit.Text(std::to_string(hero.maxHp), 24.0f, nameLeft + label + 10.0f, kPanelTop + 142.0f, 0.0f, menucolor::kInk, true);
    kit.Text(hero.text, 21.0f, kPanelLeft + 32.0f, kPanelTop + 238.0f, 0.0f, menucolor::kInk);

    float y = kPanelTop + 302.0f;
    const auto row = [&](const std::string& icon, const std::string& kind, const std::string& name, const std::string& text) {
        if (icon.empty()) {
            kit.Ring({kPanelLeft + 58.0f, y}, 13.0f, 3.0f, menucolor::Core(color, 0.6f), color, 0.6f, 12.0f);
        } else {
            kit.Icon(icon, kPanelLeft + 58.0f, y, 50.0f, menucolor::kInk);
        }
        const float left = kPanelLeft + 100.0f;
        const float width = kit.Text(name, 22.0f, left, y - 13.0f, 0.0f, menucolor::kWhite);
        kit.Text(kind, 15.0f, left + width + 12.0f, y - 12.0f, 0.0f, menucolor::kDim);
        kit.Text(text, 17.0f, left, y + 15.0f, 0.0f, menucolor::kItem);
        y += 68.0f;
    };
    const survivor::AbilityInfo& primary = survivor::GetAbilityInfo(hero.primaryAbility.kind);
    const survivor::AbilityInfo& ultimate = survivor::GetAbilityInfo(hero.ultimate.kind);
    row(primary.icon, "主武器", hero.primaryAbility.name, primary.summary);
    row(ultimate.icon, "必殺技", hero.ultimate.name, ultimate.summary);
    if (hero.trait.kind != survivor::TraitKind::None) {
        row("", "固有", hero.trait.name, survivor::GetTraitInfo(hero.trait.kind).describe(hero.trait));
    }
}

} // namespace gameplay
