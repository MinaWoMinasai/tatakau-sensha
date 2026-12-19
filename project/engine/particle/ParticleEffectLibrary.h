#pragma once
#include "ParticleEmitterConfig.h"
#include <map>
#include <string>

namespace myEngine {

/// @brief 粒の設定を名前ごとに持つ表。ファイル（effects/particles.json）から読み、編集した結果を保存する。
class ParticleEffectLibrary {
public:
    /// @brief ファイルを読み、名前ごとに登録する。もう一度呼べば読み直す。
    bool Load();
    /// @brief 登録してある設定を、すべてファイルへ保存する。
    bool Save() const;
    /// @brief 設定を登録する。同じ名前があれば置き換える。
    void Register(const std::string& name, const ParticleEmitterConfig& config);
    /// @brief 名前の設定を返す。なければ nullptr。
    const ParticleEmitterConfig* Find(const std::string& name) const;

    /// @brief すべての設定を返す。
    const std::map<std::string, ParticleEmitterConfig>& GetAll() const
    {
        return effects_;
    }

private:
    std::map<std::string, ParticleEmitterConfig> effects_;
};

} // namespace myEngine
