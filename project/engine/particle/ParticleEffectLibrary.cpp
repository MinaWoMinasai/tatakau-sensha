#include "ParticleEffectLibrary.h"
#include "LogWrite.h"
#include "ResourcePaths.h"
#include "Utf8Path.h"
#include <fstream>

namespace myEngine {
namespace {
std::string EffectsPath()
{
    return ResourcePaths::GameRoot() + "/effects/particles.json";
}
} // namespace

bool ParticleEffectLibrary::Load()
{
    std::ifstream file(Utf8ToPath(EffectsPath()));
    const nlohmann::json json = nlohmann::json::parse(file, nullptr, false);
    if (!json.is_object()) {
        LogWrite().Log("[ParticleEffectLibrary] 粒の設定を読めない: " + EffectsPath() + "\n");
        return false;
    }
    try {
        for (const auto& [name, values] : json.items()) {
            ParticleEmitterConfig config;
            config.FromJson(values);
            Register(name, config);
        }
    }
    catch (const nlohmann::json::exception& error) {
        LogWrite().Log("[ParticleEffectLibrary] 粒の設定の値が正しくない: " + std::string(error.what()) + "\n");
        return false;
    }
    return true;
}

bool ParticleEffectLibrary::Save() const
{
    nlohmann::json json;
    for (const auto& [name, config] : effects_) {
        json[name] = config.ToJson();
    }
    std::ofstream file(Utf8ToPath(EffectsPath()));
    file << json.dump(4) << '\n';
    return file.good();
}

void ParticleEffectLibrary::Register(const std::string& name, const ParticleEmitterConfig& config)
{
    effects_[name] = config;
}

const ParticleEmitterConfig* ParticleEffectLibrary::Find(const std::string& name) const
{
    const auto it = effects_.find(name);
    return it != effects_.end() ? &it->second : nullptr;
}

} // namespace myEngine
