#!/bin/bash

mkdir android-project/app/src/main/assets
cp freesprite/*.ttf android-project/app/src/main/assets/
cp freesprite/assets/* android-project/app/src/main/assets/

cd android-project/app/jni

git clone --recursive https://github.com/libsdl-org/SDL.git
cd SDL
git checkout release-3.4.22
cd ..
git clone --recursive https://github.com/libsdl-org/SDL_image.git
cd SDL_image
git checkout release-3.4.10
cd ..
git clone --recursive https://github.com/libsdl-org/SDL_ttf.git
#git clone --recursive https://github.com/libsdl-org/SDL_net.git
git clone --recursive https://github.com/libsdl-org/SDL_net.git
cd SDL_net
git checkout release-3.2.0
cd ..
git clone --recursive https://github.com/madler/zlib.git
git clone --recursive https://github.com/AOMediaCodec/libavif.git
cd zlib
git checkout v1.3.1.2
cd ..
git clone --recursive https://github.com/EasyRPG/liblcf.git
cd src
ln -s "../../../../freesprite" voidsprite
