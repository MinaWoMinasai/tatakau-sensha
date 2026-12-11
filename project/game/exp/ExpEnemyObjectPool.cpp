#include "game/exp/ExpEnemyObjectPool.h"
#include <algorithm>

namespace expenemy {
namespace {
constexpr size_t kMaxObjects = 320;
}

ObjectPool& ObjectPool::Shared()
{
    static ObjectPool pool;
    return pool;
}

void ObjectPool::AddUser()
{
    ++users_;
}

void ObjectPool::RemoveUser()
{
    users_ = (std::max)(0, users_ - 1);
    if (users_ == 0) {
        objects_.clear();
    }
}

std::unique_ptr<myEngine::Object3d> ObjectPool::Take()
{
    if (objects_.empty()) {
        auto object = std::make_unique<myEngine::Object3d>();
        object->Initialize();
        return object;
    }
    std::unique_ptr<myEngine::Object3d> object = std::move(objects_.back());
    objects_.pop_back();
    object->ResetMaterialToDefault();
    return object;
}

void ObjectPool::Return(std::unique_ptr<myEngine::Object3d> object)
{
    if (object && users_ > 0 && objects_.size() < kMaxObjects) {
        objects_.push_back(std::move(object));
    }
}
} // namespace expenemy
