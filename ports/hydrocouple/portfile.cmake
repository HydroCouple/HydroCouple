# SHA512 is of the tag's source archive, so a new version's can only be filled in
# once its tag is pushed: set 0, and vcpkg prints the value when it refuses it.
# Until then the new version installs with --head.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO HydroCouple/HydroCouple
    REF "v${VERSION}"
    SHA512 2ffc8d832fc1a195655f8ecc649fec694721b2ec7816672186cbb69903eb3536d402b9b1853fa0dd8cd90367a6a3b08bac355cee650f4518ef029cda75f2202e
    HEAD_REF dev
)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DHYDROCOUPLE_BUILD_TESTS=OFF
)

vcpkg_cmake_install()

vcpkg_cmake_config_fixup(CONFIG_PATH lib/cmake/HydroCouple)

file(REMOVE_RECURSE
    "${CURRENT_PACKAGES_DIR}/debug"
    "${CURRENT_PACKAGES_DIR}/lib"
)

file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/License")
