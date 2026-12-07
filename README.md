# ContactGlove MotionBuilder Plugin V2

[日本語](README.ja.md)

Use ContactGlove3 Pro to animate a hand skeleton in Autodesk MotionBuilder and record finger motion in a take.

[User guide](https://docs.melt-interface-technologies.com/en/docs/contact/sdks/motionbuilder-v2) · [Recording and saving](https://docs.melt-interface-technologies.com/en/docs/contact/sdks/motionbuilder-v2/recording)

## Requirements

- Windows 11 (x64).
- Autodesk MotionBuilder 2024, 2025, 2026, or 2027. The installer includes a separate plugin for each of these versions.
- ContactGlove3 Pro and [DivingStation](https://melt-interface-technologies.com/download/?product=contactglove3pro) 2.0.0 or later.

For ContactGlove1 or ContactGlove2, use [MotionBuilder Plugin V1](https://docs.melt-interface-technologies.com/en/docs/contact/sdks/motionbuilder).

## Get started

1. Close MotionBuilder. On the [GitHub Releases page](https://github.com/MeltInterfaceTechnologies/ContactGloveMotionBuilderPluginV2/releases), download `ContactGloveMotionBuilderV2_Installer_<version>.exe`. Run it and select your installed MotionBuilder version.
2. Start DivingStation, connect and calibrate your gloves, and check that finger tracking works. For a first setup, run DivingStation and MotionBuilder on the same PC.
3. In MotionBuilder's **Asset Browser**, open **Templates → Devices** and drag **ContactGlove v2** into the Viewer. Under **Model binding**, select **Create**.
4. Set the device to **Online** and **Live**. If DivingStation asks you to approve the connection, allow it. Move your fingers and check that the hand skeleton follows.

The defaults for a same-PC connection are DivingStation IP `127.0.0.1`, DivingStation port `25791`, and receive port `25788`. Take the device offline before changing its settings. If you use more than one glove pair, add a device for each pair, set a different **Receive port** on each device, and select the left and right gloves by ID instead of **Auto**.

## Choose a skeleton source

- **Retargeted** (default) uses finger motion adjusted by the SDK retargeting profile in DivingStation. The device shows the profile for each hand when it can identify it.
- **Raw (before retargeting)** uses finger motion before those profile adjustments.

For a full-body character, drive the wrist position and rotation with your body tracking or rig. The plugin supplies finger motion relative to the wrist.

## Record and save

Enable **Recording** for the device and select the take to record into. In the transport controls, click **Record**, then **Play** to start recording. When you finish, click **Stop**, turn off **Live** and **Recording**, and play back the take to check the finger motion. Use **File → Save As** to save the scene as FBX. Include the device, hand skeleton, and recorded take in the save options.

## License

The plugin is licensed under [Apache-2.0](LICENSE.md). See [NOTICE](NOTICE.md) and [Third-Party Notices](THIRD_PARTY_NOTICES.md) for dependencies.
