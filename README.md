# cs4612-p2p-file-transfer

CS4612 Secure Software Development P2P File Transfer in C++


## Build Instructions

### Pre-requisities:


```
    Arch Linux: sudo pacman -S botan
    Fedora Linux: sudo dnf install botan
```

### Compilation

```
   cmake .
   make
```

### Running programs

```

Linux: `./build/p2p_transfer`


## Runtime 

Linux: 

Relay server:
``` ./build/p2p_transfer tracker <port> ```

Client:

``` ./build/p2p_transfer client <tracker ip> <tracker port> <peer port> ```


