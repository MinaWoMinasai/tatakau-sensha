#pragma once
// 当たり判定の陣営（属性）のビットを決めるファイル。各 Collider は自分の属性と、当たる相手の属性を重ねたマスクを持ち、
// CollisionManager はどちらかのマスクが相手の属性を含む組だけを調べる。定数だけなので .cpp は無い。
#include <cstdint>

// プレイヤー陣営
const uint32_t kCollisionAttributePlayer = 1 << 0;
// 敵陣営
const uint32_t kCollisionAttributeEnemy = 1 << 1;
// 敵の弾陣営
const uint32_t kCollisionAttributeEnemyBullet = 1 << 2;
// プレイヤー弾陣営
const uint32_t kCollisionAttributePlayerBullet = 1 << 3;
// プレイヤードローン陣営
const uint32_t kCollisionAttributePlayerDrone = 1 << 4;
// 経験値敵・中立オブジェクト寄りの敵陣営
const uint32_t kCollisionAttributeExpEnemy = 1 << 5;
// ボスと敵対する経験値敵が撃つ弾
const uint32_t kCollisionAttributeHostileExpEnemyBullet = 1 << 6;
