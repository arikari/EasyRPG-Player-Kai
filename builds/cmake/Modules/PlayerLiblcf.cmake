# Keep an existing developer checkout untouched. Clean builds use the same
# published base plus the compatibility changes shipped with this Player.
set(PLAYER_LIBLCF_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/lib/liblcf" CACHE PATH "Local patched liblcf source")
set(LIBLCF_PATH "${PLAYER_LIBLCF_SOURCE}")
if(EXISTS "${LIBLCF_PATH}/CMakeLists.txt")
	return()
elseif(EXISTS "${LIBLCF_PATH}")
	message(FATAL_ERROR "Existing liblcf is incomplete; inspect it without deleting local files: ${LIBLCF_PATH}")
endif()

include(FetchContent)
find_package(Git REQUIRED)
set(liblcf_patch "${CMAKE_CURRENT_SOURCE_DIR}/builds/patches/liblcf-maniac-250921.patch")
file(SHA256 "${liblcf_patch}" liblcf_patch_hash)
# A changed patch gets a fresh source directory, including with a restored CI cache.
FetchContent_Declare(player_liblcf
	URL "https://codeload.github.com/EasyRPG/liblcf/tar.gz/2df84eb9dc9ce239dc0627763f7e4c92e9a2aabb"
	URL_HASH SHA256=767dd5353dcb9bc792b215bd33c935eda6ea4b1bde7ad3da150d210ad573d6d8
	SOURCE_DIR "${CMAKE_BINARY_DIR}/_deps/liblcf-${liblcf_patch_hash}"
	PATCH_COMMAND "${GIT_EXECUTABLE}" init --quiet .
		COMMAND "${GIT_EXECUTABLE}" -c core.autocrlf=false apply --whitespace=nowarn "${liblcf_patch}")
FetchContent_MakeAvailable(player_liblcf)
set(LIBLCF_PATH "${player_liblcf_SOURCE_DIR}")
