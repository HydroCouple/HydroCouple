# SHA512 is of the tag's source archive, so a new version's can only be filled in
# once its tag is pushed: set 0, and vcpkg prints the value when it refuses it.
# Until then the new version installs with --head.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO HydroCouple/HydroCouple
    REF "v${VERSION}"
    SHA512 700f0e72f23a106e0148de2170f082d31228e482e08867cb37711f4b05dc1ed9ace612af7392d4766b761551af2820f4dc2f313a1df4cf96df2b71c718739696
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
