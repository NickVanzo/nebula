find_path(TINYGLTF_INCLUDE_DIR tinygltf.h
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}"
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(tinygltf DEFAULT_MSG TINYGLTF_INCLUDE_DIR)

# Create the tinygltf::tinygltf target if found
if(tinygltf_FOUND AND NOT TARGET tinygltf::tinygltf)
    add_library(tinygltf::tinygltf INTERFACE IMPORTED)
    set_target_properties(tinygltf::tinygltf PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${TINYGLTF_INCLUDE_DIR}"
    )
endif()