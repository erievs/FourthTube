You need:

 - devkitPro with devkitARM r63 or higher (older versions are untested)
 - ```3ds-curl```, ```3ds-libjpeg-turbo```, ```3ds-libpng```, ```3ds-zlib```, and ```3ds-mbedtls``` installed in portlibs of devkitPro  
   You can install them by opening devkitPro msys2 and typing ```pacman -S [package name]```.
 - To build the `.cia` file (optional if you only need `.3dsx`), download the following tools and place them in a directory on your `PATH`:
   - [makerom](https://github.com/3DSGuy/Project_CTR/releases/tag/makerom-v0.19.0)
   - [bannertool](https://github.com/carstene1ns/3ds-bannertool/releases/tag/1.2.3)

Simply run ```make``` in a terminal in the root directory to build it.  

 - Building of dependency libraries (optional)  
   For ffmpeg, follow `build.txt` in `library/FFmpeg`  
   For libctru, just type ```make``` in `library/libctru/source/libctru`  
