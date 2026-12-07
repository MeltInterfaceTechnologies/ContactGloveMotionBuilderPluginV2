# ContactGlove MotionBuilder Plugin V2

[English](README.md)

ContactGlove3 Proの指の動きをAutodesk MotionBuilderに取り込み、手の骨格を動かしたり、テイクに録画したりできます。

[利用ガイド](https://docs.melt-interface-technologies.com/ja/docs/contact/sdks/motionbuilder-v2) · [録画と保存](https://docs.melt-interface-technologies.com/ja/docs/contact/sdks/motionbuilder-v2/recording)

## 動作環境

- Windows 11（x64）
- Autodesk MotionBuilder 2024、2025、2026、2027。インストーラーには各バージョン用のプラグインが入っています。
- ContactGlove3 Proと[DivingStation](https://melt-interface-technologies.com/download/?product=contactglove3pro) 2.0.0以降。

ContactGlove1・2には[MotionBuilder Plugin V1](https://docs.melt-interface-technologies.com/ja/docs/contact/sdks/motionbuilder)をお使いください。

## はじめに

1. MotionBuilderを終了します。[GitHub Releases](https://github.com/MeltInterfaceTechnologies/ContactGloveMotionBuilderPluginV2/releases)から `ContactGloveMotionBuilderV2_Installer_<version>.exe` をダウンロードして実行し、お使いのMotionBuilderのバージョンを選びます。
2. DivingStationを起動し、グローブを接続してキャリブレーションします。指の動きが反映されることを確認してください。初めて使うときは、DivingStationとMotionBuilderを同じPCで起動すると設定が簡単です。
3. MotionBuilderの「Asset Browser」で「Templates」→「Devices」を開き、「ContactGlove v2」をViewerにドラッグします。「Model binding」で「Create」を選びます。
4. Deviceの「Online」と「Live」をオンにします。DivingStationに接続の承認が表示された場合は、接続を許可します。指を動かし、手の骨格が追従するか確認してください。

同じPCで接続する場合の既定値は、DivingStation IPが `127.0.0.1`、DivingStation portが `25791`、Receive portが `25788` です。設定を変更するときはDeviceをオフラインにします。複数ペアを使う場合は、ペアごとにDeviceを追加し、「Receive port」を分けます。左右のグローブは「Auto」ではなくIDで選びます。

## 取り込む指の動きを選ぶ

- 「Retargeted」（既定）：DivingStationのSDK用リターゲティングプロファイルで調整した指の動きを取り込みます。使用中のプロファイルを取得できると、左右別に表示します。
- 「Raw (before retargeting)」：プロファイルで調整する前の指の動きを取り込みます。

全身モデルと組み合わせる場合は、手首の位置と回転を全身トラッキングやリグで動かします。プラグインは、手首を基準とした指の動きを取り込みます。

## 録画と保存

Deviceの「Recording」をオンにして、録画先のテイクを選びます。トランスポートコントロールで「Record」を押してから「Play」を押すと録画が始まります。録画を終えるには「Stop」を押します。「Live」と「Recording」をオフにしてテイクを再生し、指の動きを確認してください。「File」→「Save As」で、Device・手の骨格・録画したテイクを含めてFBXに保存します。

## ライセンス

プラグインのライセンスは[Apache-2.0](LICENSE.md)です。依存するソフトウェアのライセンスは[NOTICE](NOTICE.md)と[Third-Party Notices](THIRD_PARTY_NOTICES.md)を参照してください。
