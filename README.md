# たたかうせんしゃ

**戦車を操り、湧き続ける敵の群れを倒しながらレベルを上げて生き残る、見下ろし型シューティング。**

C++ / DirectX 12 による自作エンジンで制作しています。撃ち続けると熱がたまる主武器と必殺技で戦い、レベルアップのたびに副武器やパークを選んで機体を育てます。

作者：**MinaWoMinasai**
公式リポジトリ：[MinaWoMinasai/tatakau-sensha](https://github.com/MinaWoMinasai/tatakau-sensha)

作品紹介とソースレビューのために公開しています。自作部分の利用条件は[COPYRIGHT.md](COPYRIGHT.md)、第三者製コード・素材の表示は[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)を参照してください。

## ゲームの特徴

- 広い場に四方から敵が湧き続け、時間とともに数と強さが増していきます。精鋭や宿敵（ボス）も現れます。
- 主武器は撃ち続けると熱がたまり、上がりきるとしばらく撃てません。敵に与えたダメージでたまるゲージで、Q の必殺技（自動で狙う弾幕）を使えます。
- 敵が落とす経験値でレベルが上がり、副武器・パーク・機体のスキルの中から選んで強くします。波の合間にはショップで買い物ができます。
- ネオン表現と、実際のゲーム処理を使ったタイトル背景デモ。
- 操作を学ぶチュートリアル（Esc の長押しで飛ばせます）。

強化はランごとの成長で、次のランへは持ち越しません。チュートリアルの履修状態と設定はローカルに保存します。

## 操作方法

タイトルの「はじめる」から開始します。キーボードとマウス、またはゲームパッドを使用します。

| 入力 | 操作 |
| --- | --- |
| WASD | 移動 |
| マウス | 照準 |
| 左クリック／長押し | 撃つ。メニューでは選択・決定 |
| Q | 必殺技（ゲージがたまったとき） |
| 1～3 / Enter | レベルアップの選択 |
| Esc | ポーズ。チュートリアル中は長押しで飛ばす |

制作向けの調整パネル（F2）・機体の表（F3）・試す場（F4）はDevelopmentだけで使えます。Neon Skinned Previewのモデル・素材の情報は[モデルREADME](project/resources/models/neon_hologram/README.md)にあります。

## 開発環境・ビルド方法

Windows / x64、C++20、DirectX 12を使用します。「C++によるデスクトップ開発」、Windows SDK、CMake / Ninjaをインストールしてください。実行にはDirectX 12対応環境が必要です。同梱の日本語フォントに加え、UIの一部でWindowsのMeiryoを使用します。

プロジェクト既定はVisual Studio 2026 / MSVC v145、GitHub ActionsはVisual Studio 2022 / MSVC v143です。

### 1. 外部依存について

Assimp v5.4.3（glTF importerのみ）は、VS 2022（v143）でビルドした`project/externals/assimp/lib/assimp-vc143-mt.lib`と`runtime/assimp-vc143-mt.dll`を同梱しています。クローンやZIPのダウンロード後、追加の準備なしでビルドできます（VS 2026でもそのまま使えます）。

Assimpを手元で作り直したい場合だけ、リポジトリのルートで次を実行します（初回はAssimpのダウンロードにネットワーク接続が必要です）。

```powershell
.\project\build\bootstrap_dependencies.ps1 -Force
```

スクリプトはインストール済みのVisual Studio（2026・2022のどちらでも、新しいほうを優先）からC++ / CMake / Ninjaを探してビルドします。作り直したライブラリ（VS 2026なら`assimp-vc145-mt`）はGit管理対象外で、あればそちらが優先されます。次のパスではCMakeが失敗することがあるため、短い英数字だけのパス（例：`C:\dev\tatakau-sensha`）で実行してください。

- パスが長すぎる場合（オブジェクトファイルのパスが250文字を超えるため）
- 日本語などを含むパスから実行した場合

### 2. Releaseをビルドする

Visual StudioのDeveloper PowerShellで、環境に合う一方を実行します。

```powershell
# VS 2022 / CIと同じ指定
MSBuild.exe project/MyEngine.sln /m /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /p:MyEngineDeveloperTools=false

# VS 2026 / プロジェクト既定のv145
MSBuild.exe project/MyEngine.sln /m /p:Configuration=Release /p:Platform=x64 /p:MyEngineDeveloperTools=false
```

GUIでは`project/MyEngine.sln`を開き、Release / x64を選びます。ツールセットは、VS 2026で開くとv145、VS 2022で開くとv143が自動で選ばれます（変更や再ターゲットは不要です）。

| ソリューション構成 | 実際のプロジェクト構成 | 開発機能の標準値 |
| --- | --- | --- |
| Release / x64 | Release | OFF |
| Development / x64 | Development | ON |
| Debug / x64 | Developmentに割り当て済み | ON |

`.vcxproj`自体にはDebug定義もありますが、ソリューションのDebugはDevelopmentをビルドします。

### 3. 起動する

出力は`generated/outputs/Release/MyEngine.exe`です。素材の相対パスを解決できるよう、作業ディレクトリを`project`にします。

```powershell
Push-Location project
try {
    & ..\generated\outputs\Release\MyEngine.exe --project resources/projects/tank_game.project.json
} finally {
    Pop-Location
}
```

実行ファイルだけをコピーしても動作しません。配布にはAssimp、DXC / DXILのDLL、`resources`と対応する第三者表示が必要です。

## リポジトリ構成・ソースの入口

| 場所 | 内容 |
| --- | --- |
| `project/main.cpp` | 起動、プロジェクト選択、終了処理 |
| `project/game/scene/` | タイトル、ゲームへの入口、制作向けシーン |
| `project/game/session/`・`run/session/` | 更新順、ランの進行（湧き方・レベルアップ・ショップ・宿敵・チュートリアル） |
| `project/game/run/` | 機体・副武器・パーク・ショップ・湧き方の設定、敵の種類の表 |
| `project/game/player/`・`enemy/`・`exp/` | 攻撃・移動、敵・ボス |
| `project/game/ui/`・`editor/` | 画面の部品、調整パネルと機体の表 |
| `project/engine/` | 描画、入力、音声、シーン管理 |
| `project/resources/` | シェーダー、設定、モデル、画像、音声、フォント |
| `project/externals/` | 第三者ライブラリ |
| `project/build/` | クローン後のビルドに必要な依存準備 |
| `licenses/third-party/` | 補完した第三者ライセンス本文 |
| `.github/workflows/` | ビルドと不要ファイルの検査 |
| `generated/` | ローカルのビルド・テスト成果物 |

[ゲームの進行](project/game/run/session/SurvivorRunController.h)、[設定](project/game/run/SurvivorSpawnConfig.h)、[プレイヤー](project/game/player/actor/Player.cpp)がゲーム進行と戦闘を読む入口です。プレイヤーは`actor/`、`combat/`、`progression/`、`ui/`、`editor/`へ役割ごとに分離しています。

`docs/`、`project/tools/`、ルートの`tools/`は**フォルダー全体をローカル専用**にしています。既存の調査資料・補助ツール・回帰テストは作者の手元に残し、新しく追加するファイルとサブフォルダーも自動でGit対象外になります。クローンには含まれません。GitHub Actionsは共有ソースのビルドと、これらのローカルファイルが混入していないことを検査します。

## 作者・著作権

**Copyright © 2025-2026 MinaWoMinasai. All Rights Reserved.**

作者が権利を持つ自作部分の表示です。第三者のライセンスによる権利は妨げません。詳しくは[COPYRIGHT.md](COPYRIGHT.md)と[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)を参照してください。

## 配布する前に

配布する前に、[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)の「配布する前に」の項目（DXC の再配布条件、素材の入手元など）を確かめてください。
