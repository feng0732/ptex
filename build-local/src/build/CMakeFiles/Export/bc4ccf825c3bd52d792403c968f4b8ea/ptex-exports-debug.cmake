#----------------------------------------------------------------
# Generated CMake target import file for configuration "Debug".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "Ptex::Ptex_static" for configuration "Debug"
set_property(TARGET Ptex::Ptex_static APPEND PROPERTY IMPORTED_CONFIGURATIONS DEBUG)
set_target_properties(Ptex::Ptex_static PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_DEBUG "CXX"
  IMPORTED_LOCATION_DEBUG "${_IMPORT_PREFIX}/lib/libPtex.a"
  )

list(APPEND _cmake_import_check_targets Ptex::Ptex_static )
list(APPEND _cmake_import_check_files_for_Ptex::Ptex_static "${_IMPORT_PREFIX}/lib/libPtex.a" )

# Import target "Ptex::Ptex_dynamic" for configuration "Debug"
set_property(TARGET Ptex::Ptex_dynamic APPEND PROPERTY IMPORTED_CONFIGURATIONS DEBUG)
set_target_properties(Ptex::Ptex_dynamic PROPERTIES
  IMPORTED_LINK_DEPENDENT_LIBRARIES_DEBUG "libdeflate::libdeflate_shared"
  IMPORTED_LOCATION_DEBUG "${_IMPORT_PREFIX}/lib/libPtex.so.2.4"
  IMPORTED_SONAME_DEBUG "libPtex.so.2.4"
  )

list(APPEND _cmake_import_check_targets Ptex::Ptex_dynamic )
list(APPEND _cmake_import_check_files_for_Ptex::Ptex_dynamic "${_IMPORT_PREFIX}/lib/libPtex.so.2.4" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
