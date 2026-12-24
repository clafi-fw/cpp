add_library(ClaFi STATIC ${clafi_sources})
set(clafi_version_file "${CMAKE_CURRENT_SOURCE_DIR}/../version.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${clafi_version_file}")
file(STRINGS "${clafi_version_file}" clafi_version LIMIT_COUNT 1)
set_property(SOURCE Application/Application.Information.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS "CLAFI_FRAMEWORK_VERSION=L\"${clafi_version}\"")
target_sources(ClaFi PUBLIC FILE_SET CXX_MODULES FILES ${clafi_modules})

target_include_directories(ClaFi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Controls")
# The compiler reads the same target features when producing and importing each module.
target_compile_options(ClaFi PUBLIC -mavx2 -mfma -Wno-unknown-pragmas)

# Separate sections let the linker discard unused functions and data within a module.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_compile_options(ClaFi PUBLIC
        "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-ffunction-sections;-fdata-sections>")
    target_link_options(ClaFi INTERFACE
        "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:LINKER:--gc-sections>")
endif()

if(NOT CLAFI_COMPACT_EVENTS)
    target_compile_definitions(ClaFi PUBLIC CLAFI_COMPACT_EVENTS=0)
endif()
if(CLAFI_DIAGNOSTIC)
    target_compile_definitions(ClaFi PUBLIC CLAFI_DIAGNOSTIC=1)
endif()

foreach(brick IN LISTS clafi_bricks)
    if(${brick}_LIBRARY)
        add_library(ClaFi${brick} STATIC EXCLUDE_FROM_ALL)
        clafi_add_units(ClaFi${brick} PUBLIC ${${brick}_units})
        clafi_library_dependencies("${brick}" libraries)
        target_link_libraries(ClaFi${brick} PUBLIC ${libraries} ClaFi)
    endif()
endforeach()
