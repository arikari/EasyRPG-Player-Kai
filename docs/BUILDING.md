# Building

## Dependencies

If your operating system has a package manager, we recommend installing the
dependencies with it.

In case you want to compile the dependencies yourself, you can find them,
except for [liblcf], in our [buildscripts] repository.


## Standard build with CMake

Building requirements:

- pkg-config (only on Linux)
- CMake 3.22 or newer

Step-by-step instructions:

    tar xf easyrpg-player-0.8.2.tar.xz    # unpack the tarball
    cd easyrpg-player-0.8.2               # enter in the package directory
    cmake . -DCMAKE_BUILD_TYPE=Release -DPLAYER_BUILD_LIBLCF=ON    # configure project
    cmake --build .                       # compile the executable
    sudo cmake --build . --target install # install system-wide

CMake is the only supported way to build Player. On Windows all dependencies
must be installed with [vcpkg].

For local Windows builds, use the repository's PowerShell entry point:

```powershell
$vcpkg = '<buildscripts>/windows/vcpkg'
& ./builds/cmake/build-windows.ps1 -BuildDirectory C:/build/player `
    -ConfigureArguments @(
        "-DCMAKE_TOOLCHAIN_FILE=$vcpkg/scripts/buildsystems/vcpkg.cmake",
        '-DVCPKG_TARGET_TRIPLET=x64-windows-static',
        '-DPLAYER_BUILD_LIBLCF=ON'
    )
```

Kai requires liblcf 0.8.2 with the save-field changes in
`builds/patches/liblcf-maniac-250921.patch`. With `PLAYER_BUILD_LIBLCF=ON`
and no local checkout, CMake fetches and patches the pinned source.
If `lib/liblcf` contains older local changes, keep it intact and select a
separate checkout using `-DPLAYER_LIBLCF_SOURCE=C:/build/liblcf-082`.
Check out EasyRPG/liblcf at `2df84eb9dc9ce239dc0627763f7e4c92e9a2aabb`,
run `git apply --check` with the absolute patch path there, then apply it
once. A successful `git apply --reverse --check` means it is already applied.

Use an ASCII path for the build directory, including when using an existing
junction. The script also creates an ASCII source junction for a fresh build
when needed. Existing builds reuse their cached source and CMake executable.
Both configuration and compilation run from the ASCII build directory:
Windows CMake lookup can crash from a non-ASCII working directory even when
the `-S` and `-B` arguments already use ASCII aliases. No global environment
changes are required. To rebuild the existing non-UI tests, pass
`-Targets @('EasyRPG_Player_exe', 'test_runner_player')` with tests enabled in
the build cache.


## libretro core

Additional commands required before building:

    git submodule init   # Init submodules
    git submodule update # Clone libretro-common submodule

Invoke CMake with these additional parameters:

    -DPLAYER_TARGET_PLATFORM=libretro -DBUILD_SHARED_LIBS=ON|OFF

Set shared libs to ON or OFF depending on which type of libraries RetroArch
uses on the platform you are targeting.


## Android APK

Use a Git checkout of Kai. The source distribution omits the Android project.
Install SDK platform 36, NDK 28.2.13676358, CMake 3.22.1 and a JDK compatible
with Gradle 8.13. Build the dependencies with the Android scripts in
[buildscripts]. The toolchain directory must contain one `<ABI>-toolchain`
subdirectory per selected ABI.

From `builds/android`, build an unsigned release for ARM64 with

    ./gradlew -PtoolchainDirs=/path/to/android -PABI_FILTERS_RELEASE=arm64-v8a \
        -PandroidUnsignedRelease=true \
        -PcmakeOptions="-DPLAYER_BUILD_LIBLCF=ON" assembleRelease

With the default ABI splits enabled, release outputs are stored in
`app/build/outputs/apk/release/` as per-ABI APKs such as
`app-arm64-v8a-release-unsigned.apk` and the Universal
`app-universal-release-unsigned.apk`. Omit the ABI filter to build all
configured release ABIs.

The default build compiles the movie decoder with Bash and Make. If the host
cannot run the shell script with the selected NDK, run
`builds/android/build-movie-decoder.sh` on Linux with the same NDK version,
target ABI and API level. Pass the resulting install directory containing
`include` and `lib` to a single-ABI Gradle build, for example

    -PcmakeOptions="-DPLAYER_BUILD_LIBLCF=ON -DPLAYER_ANDROID_MOVIE_PREFIX=C:/build/ffmpeg-arm64/install"

On Windows, keep the CMake installation, SDK, Gradle cache, temporary directory
and checkout on ASCII paths. A junction to CMake may still resolve to a
non-ASCII path in Ninja compiler checks.


## Nintendo and Sony Homebrew ports (Wii (U), 3DS, Switch, PSVita/PSTV)

Building requirements:

- devkitPPC for Wii and Wii U
- devkitARM for 3DS
- devkitA64 for Switch
- vitasdk for PSVita/PSTV

You can get them at [devkitpro.org] and [vitasdk.org].

Invoke CMake with these additional parameters:

    -DCMAKE_TOOLCHAIN_FILE=<DEVKITPRO>/cmake/3DS|Switch|Wii|WiiU.cmake
                         (or <VITASDK>/share/vita.toolchain.cmake)

Switch, Wii U and 3DS support shipping games, use these parameters:

    -DPLAYER_BUNDLE=ON -DPLAYER_BUNDLE_PATH=path/to/myGame


[buildscripts]: https://github.com/EasyRPG/buildscripts
[liblcf]: https://github.com/EasyRPG/liblcf
[vcpkg]: https://github.com/Microsoft/vcpkg
[devkitpro.org]: https://devkitpro.org/wiki/Getting_Started
[vitasdk.org]: https://vitasdk.org
