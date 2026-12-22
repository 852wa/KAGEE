# Changelog

## Unreleased

修正 / Fixes

- 調整レイヤーが自分自身を描画し続けて OBS が落ちる問題を修正（入れ子のシーンに同じ調整レイヤーがある場合、ステージのレイヤーに調整レイヤーを選んだ場合）/ OBS no longer crashes when an adjustment layer ends up drawing itself (the same layer in nested scenes, or used as a stage layer)
- 半透明の部分にレンズ・レトロ・グリッチ・ライティング・カラーグレーディングを付けると暗くなる問題を修正。ビームの光も透明な部分で本来の明るさになります / Lens, Retro, Glitch, Lighting and Color Grading no longer darken semi-transparent areas; beam haze over transparent areas now has its intended brightness
- 半透明の部分を 100% より明るく照らすと、後ろの画まで明るくなる問題を修正 / Lights above 100% no longer brighten what is behind a semi-transparent area
- マウスホイールやドラッグでのカメラ操作が途中で戻る問題を修正 / Camera moves with the mouse are no longer partly undone
- 一時停止したショットの自動切替が、別の設定を変えると勝手に再開する問題を修正 / A paused auto switch no longer resumes when another setting changes
- 起動直後やシーンコレクションの切替直後に、ステージが一瞬乱れる問題を修正 / The stage no longer flashes a wrong picture right after loading
- 調整レイヤーで指定したシーンの名前を変えると効かなくなる問題を修正 / An adjustment layer keeps working after its chosen scene is renamed
- ソース名の変更中にまれに落ちる可能性がある問題を修正 / Fixed a possible crash while renaming a source used by the stage
- グリッチとレトロ（8mmフィルム）の変化の速さが、フレームレートによって遅くなる問題を修正 / Glitch and Retro (film) now change at the set rate at any frame rate
- 長時間の配信で、ライトとグリッチの BPM がずれたり、カメラの揺れがカクついたりする問題を修正 / Light and glitch BPM stay in time and camera motion stays smooth on very long streams
- 壊れた .cube ファイルで落ちる可能性がある問題を修正 / Fixed a possible crash with malformed .cube files
- パネル: 「0」の設定が「1」や「3」と表示されることがある問題を修正 / Panel: settings at 0 were sometimes shown as 1 or 3
- パネル: 新しく追加・名前変更したソースが、レイヤーのソース一覧に出ない問題を修正 / Panel: new and renamed sources now appear in the layer source list
- パネル: 「シーンに追従」がオンのとき、いまのシーンに追加したステージが操作対象にならない問題を修正 / Panel: with "follow" on, a stage added to the current scene becomes the target
- インストーラー: OBS の起動中に「OBS を終了してください」ではなくエラーが出る問題を修正 / Installer: asks to close a running OBS instead of failing with an internal error
- zip 版: 展開せずに実行したときや、管理者の許可を断ったときに、何も表示されずに閉じる問題を修正 / Zip package: explains what to do when run from inside the zip or when permission is declined

開発 / Development

- 翻訳とシェーダーの整合性チェック（`tools/check.py`、CI で実行）と、OBS を起動しない描画テスト（`test/run_headless.ps1`）を追加 / Added `tools/check.py` (runs in CI) and rendering checks without starting OBS (`test/run_headless.ps1`)

## 0.2.0

- macOS に対応（Apple シリコン / Intel のユニバーサル版、macOS 13 以降）/ macOS support (universal, macOS 13+)
  - インストーラー（.pkg、管理者パスワード不要）と zip / .pkg installer (no admin password) and zip
- OpenGL レンダラーでの表示に対応（シェーダーの互換性を修正）/ Shaders now also compile on the OpenGL renderer
- push.bat（変更の送信とリリース作成）/ push.bat helper for committing, pushing and tagging releases

## 0.1.0

最初の公開版 / First public release.

- Kagee 3Dステージ: 8レイヤー、仮想カメラ、ショット（カメラ＋レイヤー配置）、カメラプリセット12種、おまかせ8ショット、シーンからの取り込み、被写界深度、自動拡大、奥行きの強さ、BPM / タップテンポ
- Kagee 調整レイヤー
- フィルター: カラーグレーディング、ライティング、レンズ、レトロ、グロー & フレア、ブラー、グリッチ、モーショントレイル
- Kagee パネル（かんたん / 詳細モード）
- 日本語 / English UI
