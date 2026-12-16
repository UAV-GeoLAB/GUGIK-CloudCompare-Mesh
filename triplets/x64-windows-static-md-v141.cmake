# vcpkg overlay triplet for our plugin's dependencies when building for CloudCompare 2.13.2
# (selected by scripts/configure.ps1 -Cc 2.13.2, see scripts/CcTargets.ps1).
#
# - static libraries: linked into the plugin DLL, nothing extra to ship next to it
# - dynamic CRT (/MD): same C/C++ runtime as CloudCompare 2.13.2 and the plugin
# - toolset v141 (14.16): the toolset of the official CloudCompare 2.13.2 build. A static
#   library built with a newer toolset is not guaranteed to link with the v141 linker.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_PLATFORM_TOOLSET v141)
set(VCPKG_PLATFORM_TOOLSET_VERSION 14.16)
