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

### Running programs

```

Linux and MacOS: `./build/p2p_transfer`


## Runtime 


Relay server:
``` ./build/p2p_transfer tracker <port> ```

Client:

``` ./build/p2p_transfer client <tracker ip> <tracker port> <peer port> ```


