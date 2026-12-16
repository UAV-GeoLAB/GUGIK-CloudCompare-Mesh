# vcpkg overlay triplet for our plugin's dependencies when building for CloudCompare 2.14.0
# (selected by scripts/configure.ps1 -Cc 2.14.0, see scripts/CcTargets.ps1).
#
# - static libraries: linked into the plugin DLL, nothing extra to ship next to it
# - dynamic CRT (/MD): same C/C++ runtime as CloudCompare 2.14.0 and the plugin
# - toolset v143 (14.44): the toolset of the official CloudCompare 2.14.0 build, which ships
#   the 14.44 C++ runtime. A static library built with a newer toolset (e.g. 14.5x) is not
#   guaranteed to link with the 14.44 linker, or to run on the 14.44 runtime.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_PLATFORM_TOOLSET v143)
set(VCPKG_PLATFORM_TOOLSET_VERSION 14.44)
