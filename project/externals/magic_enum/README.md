# magic_enum

- 取得元: https://github.com/Neargye/magic_enum
- 版: v0.9.7（タグのコミット e046b69a3736d314fad813e159b1c192eaef92cd）
- ファイル: リポジトリの `include/magic_enum/magic_enum.hpp`（ヘッダーだけ）と `LICENSE`（MIT）。中身は変更していない。
- SHA-256:
  - magic_enum.hpp `38bef46843c8049b7dc5b3f25cc55b67b9e06ffefd1092be123bac76e6c41325`
  - LICENSE `bd227b8a5586dc73012262abfc0fc4eb84c2a91ad3f93b3591f8148fe17324d3`
- `#include "magic_enum/magic_enum.hpp"` で使う（`project/externals` が include の道に入っている）。enum の値と名前の変換に使う。値は既定で -128〜127 の範囲だけ扱える。
- 更新するときは、上の2ファイルを新しいタグのものに置き換え、この README の版とハッシュを書き換える。
