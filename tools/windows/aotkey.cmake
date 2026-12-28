# aotkey.h as CMakeLists.txt makes it on Linux with sh, whose quotes do not survive Windows' command line
file(SHA256 ${LIB} K)
string(SUBSTRING ${K} 0 15 K)
file(WRITE ${OUT} "#define AOT_KEY 0x${K}ull\n")
