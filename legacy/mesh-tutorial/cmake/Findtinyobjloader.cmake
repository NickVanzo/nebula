# Locate tiny_obj_loader.h inside the external folder
find_path(TINYOBJLOADER_INCLUDE_DIR tiny_obj_loader.h
    HINTS "${CMAKE_CURRENT_SOURCE_DIR}"
)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(tinyobjloader DEFAULT_MSG TINYOBJLOADER_INCLUDE_DIR)

# Create the tinyobjloader::tinyobjloader target if found
if(tinyobjloader_FOUND AND NOT TARGET tinyobjloader::tinyobjloader)
    add_library(tinyobjloader::tinyobjloader INTERFACE IMPORTED)
    set_target_properties(tinyobjloader::tinyobjloader PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${TINYOBJLOADER_INCLUDE_DIR}"
    )
endif()