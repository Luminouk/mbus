make uninstall
rm _build -rf
mkdir _build && cd _build
cmake ..
make -j
make install