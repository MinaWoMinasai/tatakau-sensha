#pragma once
#include "game/run/SurvivorHeroSave.h"
#include "game/run/SurvivorSpawnConfig.h"
#include "game/session/GameWorld.h"
#include <string>
#include <vector>

namespace gameplay {
/// @brief 使える機体とそのセーブ：解放・前に選んだ機体・解放ポイント・出撃の回数。出撃の外に残るのはこれだけで、強化は残さない。
class SurvivorHeroRoster {
public:
    SurvivorHeroRoster(GameWorld& world, const survivor::SpawnConfig& config) : world_(world), config_(config) {}

    /// @brief セーブを読む（無ければ新しく）。autoTest なら、人のセーブと別の場所に、毎回新しいセーブで始める。
    void Load(bool autoTest);
    void Save();
    std::string SavePath() const;

    /// @brief 設定の key の機体の番号。見つからないか、まだ使えなければ、使える最初の機体。allowLocked なら、まだの機体も選べる。
    size_t FindUsable(const std::string& key, bool allowLocked) const;
    bool IsUnlocked(size_t index) const;
    /// @brief 次に解放できる候補の機体か。
    bool IsCandidate(size_t index) const;
    /// @brief 拠点の札に並べる機体の番号（使える機体が先、まだの機体は後。札の数まで）。
    std::vector<int> CardOrder() const;

    /// @brief 選んでいる札の番号。
    int GetCard() const
    {
        return card_;
    }

    /// @brief 札を選ぶ。使える機体の札なら、その機体の番号を返す。まだの機体か、札が無ければ -1。
    int SelectCard(int card);
    /// @brief index の機体の札を選ぶ（並びに無ければ先頭）。
    void SelectCardOf(int index);
    /// @brief 選んでいる札の機体を解放する。候補で、解放ポイントが足りれば解放し、その番号を返す。できなければ -1。
    int UnlockCard();

    /// @brief 出撃を数え、選んだ機体を覚えて保存する。
    void StartSortie(const std::string& heroKey);
    /// @brief 出撃のスコアと、その機体で初めてボスを倒したボーナスを、解放ポイントに足して保存する（1回だけ）。
    void Award(const std::string& heroKey, int score, bool boss);
    /// @brief 「次の機体まであと○○」の一行。
    std::string NextHeroText() const;

    const survivor::HeroSave& GetSave() const
    {
        return save_;
    }

    /// @brief 解放ポイントを、少なくとも points にする（解放の確認用）。
    void EnsurePoints(int points);

    /// @brief この出撃で足した解放ポイント（スコアの分と、初クリアの分）。
    int GetGained() const
    {
        return gained_;
    }

    int GetBonus() const
    {
        return bonus_;
    }

private:
    GameWorld& world_;
    const survivor::SpawnConfig& config_;
    survivor::HeroSave save_{};
    bool autoTest_ = false;
    int card_ = 0;
    bool awarded_ = false;
    int gained_ = 0;
    int bonus_ = 0;
};
} // namespace gameplay
