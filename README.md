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
export ANDROID_SDK_ROOT="/home/david/Android/Sdk"
export ANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/27.2.12479018"

rm -rf build-android

/home/david/Qt/6.12.0/android_arm64_v8a/bin/qt-cmake \
  -DP2P_ANDROID_UI_PREVIEW=ON \
  -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
  -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
  -S . -B build-android -GNinja

cmake --build build-android --target apk -j"$(nproc)"
```
```
export QT_ANDROID_ROOT="/path/to/Qt/6.12.0/android_arm64_v8a"
export ANDROID_SDK_ROOT="/path/to/Android/Sdk"
export ANDROID_NDK_ROOT="/path/to/Android/Sdk/ndk/27.2.12479018"

rm -rf build-android

"$QT_ANDROID_ROOT/bin/qt-cmake" \
  -DP2P_ANDROID_UI_PREVIEW=ON \
  -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
  -DANDROID_NDK_ROOT="$ANDROID_NDK_ROOT" \
  -S . -B build-android -GNinja

cmake --build build-android --target apk -j"$(nproc)"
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


