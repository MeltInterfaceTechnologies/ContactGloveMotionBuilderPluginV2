# Build the MotionBuilder plug-in

The plug-in targets MotionBuilder 2024 through 2027 on Windows x64. Use
Visual Studio 2022 with the Desktop development with C++ workload, CMake 3.20
or later, Git, and the Open Reality SDK installed with the target version of
MotionBuilder. Python 3 enables the loopback integration test.

Run from the repository root. If the C++ SDK is already initialized in the checkout, skip the first command.

```powershell
cmake -P cmake/FetchContactGloveSDK.cmake
cmake -S . -B build/2027 -G "Visual Studio 17 2022" -A x64 `
  "-DCGMB_MOBU_SDK_DIR=C:/Program Files/Autodesk/MotionBuilder 2027/OpenRealitySDK"
cmake --build build/2027 --config Release --parallel
ctest --test-dir build/2027 -C Release --output-on-failure
cmake --install build/2027 --config Release --prefix dist/2027
```

Use a separate build directory and SDK for each MotionBuilder version. For
manual installation, close MotionBuilder and copy the DLL and its resource
directory from `dist/2027` to the corresponding MotionBuilder installation's
`bin/x64/plugins` directory. Administrator rights may be required.

For the independent core and loopback tests on Linux:

```sh
cmake -P cmake/FetchContactGloveSDK.cmake
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCGMB_BUILD_PLUGIN=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```
