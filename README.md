# cs4612-p2p-file-transfer

CS4612 Secure Software Development P2P File Transfer in C++

Currently only tested on Ubuntu 24 and Arch Linux. MacOS might work.


## Build Instructions

### Pre-requisities:


```
    Arch Linux: Compilation needed
        git clone https://aur.archlinux.org/botan2.git
        cd botan2
        makepkg -si

    Fedora Linux: 
        sudo dnf install cmake pkg-config botan2-devel
    
    MacOS: 
        brew install cmake pkg-config readline
        brew install botan@2
    
    Ubuntu Linux: sudo apt install libbotan-2-dev pkg-config

    Qt 6 Widgets (optional, for the GUI client):
        Ubuntu: sudo apt install qt6-base-dev
        Arch:   sudo pacman -S qt6-base

```

Build Botan 3 for Android to compile

```
BOTAN_VERSION=3.14.1
curl -fLO "https://botan.randombit.net/releases/Botan-${BOTAN_VERSION}.tar.xz"
tar -xf "Botan-${BOTAN_VERSION}.tar.xz"
cd "Botan-${BOTAN_VERSION}"

NDK_BIN="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin"
export AR="$NDK_BIN/llvm-ar"
export CXX="$NDK_BIN/aarch64-linux-android28-clang++"

python3 configure.py \
  --os=android \
  --cc=clang \
  --cpu=arm64 \
  --prefix="$PWD/../botan-install/android-arm64-v8a" \
  --enable-static-library \
  --disable-shared-library

make -j"$(nproc)"
make install
```

### Compilation

```
   git clone https://git.cardinalsystem.net/david/cs4612-p2p-file-transfer.git
   cd cs4612-p2p-file-transfer/
   mkdir build/
   cd build/
   cmake ..
   make
```


For Android APK:

```
Set your tool paths. The SDK defaults to `$HOME/Android/Sdk`; the NDK defaults to the newest installed version

export QT_ANDROID_ROOT="$HOME/Qt/6.12.0/android_arm64_v8a"
export ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-$HOME/Android/Sdk}"

if [ -z "${ANDROID_NDK_ROOT:-}" ]; then
  ANDROID_NDK_ROOT="$(find "$ANDROID_SDK_ROOT/ndk" \
    -mindepth 1 -maxdepth 1 -type d | sort -V | tail -n 1)"
fi
export ANDROID_NDK_ROOT

test -x "$QT_ANDROID_ROOT/bin/qt-cmake"
test -d "$ANDROID_SDK_ROOT"
test -d "$ANDROID_NDK_ROOT"
``` 
Configure, build and Install 
```
rm -rf build-android
export ANDROID_SDK_ROOT="$HOME/Android/Sdk"
export ANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/27.2.12479018"
export QT_ANDROID_ROOT="$HOME/Qt/6.12.0/android_arm64_v8a"
export BOTAN_ANDROID_ROOT="$PWD/botan-install/android-arm64-v8a"

test -f "$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake" || echo "NDK path is wrong"
test -f "$BOTAN_ANDROID_ROOT/lib/libbotan-3.a" || echo "Botan path is wrong"

"$QT_ANDROID_ROOT/bin/qt-cmake" -S . -B build-android -GNinja \
  -DBOTAN_ANDROID_ROOT="$BOTAN_ANDROID_ROOT" \
  -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
  -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-28

cmake --build build-android --target apk -j"$(nproc)"

adb install -r /path/to/apk
```

### Running programs

```

Linux and MacOS: `./build/p2p_transfer`

Qt GUI client: `./build/p2p_gui`


## Runtime 


Relay server:
``` ./build/p2p_transfer tracker <port> ```

Client (CLI):

``` ./build/p2p_transfer peer <tracker ip> <tracker port> <peer port> [announce ip] ```

Client (GUI):

``` ./build/p2p_gui ```

In the GUI, fill in the tracker IP/port and local seeder port, click **Start**, then use **Share**, **Refresh**, and **Download selected**.

To view logs in ADB:

`adb logcat --pid=$(adb shell pidof -s net.cardinalsystem.p2pfiletransfer)`

