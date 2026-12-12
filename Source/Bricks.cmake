# Each application lists its roots in <target>.bricks.txt, one per line.
# CMake includes this file at configure time. MSBuild runs it before scanning modules.
if(CMAKE_SCRIPT_MODE_FILE)
    cmake_minimum_required(VERSION 3.20)
endif()
include_guard(DIRECTORY)

set(clafi_application_source "${CMAKE_CURRENT_LIST_DIR}/Application/Application.Bricks.cpp")

macro(clafi_brick name)
    cmake_parse_arguments(${name} "" "" "SOURCES;DEPENDS;PROVIDES;REQUIRES" ${ARGN})
    if(${name}_UNPARSED_ARGUMENTS OR ${name}_KEYWORDS_MISSING_VALUES
        OR NOT ${name}_SOURCES OR "${name}" IN_LIST clafi_bricks)
        message(FATAL_ERROR "Invalid or duplicate ClaFi brick '${name}'")
    endif()
    list(APPEND clafi_bricks "${name}")
    foreach(pattern IN LISTS ${name}_SOURCES)
        file(GLOB units "${CMAKE_CURRENT_LIST_DIR}/${pattern}")
        if(NOT units)
            message(FATAL_ERROR "${name} owns no files matching '${pattern}'")
        endif()
        foreach(unit IN LISTS units)
            if(unit IN_LIST clafi_brick_sources)
                message(FATAL_ERROR "${name} repeats ownership of ${unit}")
            endif()
            list(APPEND clafi_brick_sources "${unit}")
            list(APPEND ${name}_units "${unit}")
        endforeach()
    endforeach()
endmacro()

clafi_brick(Grids
    SOURCES Controls/Grids/*.cppm Controls/Grids/*.cpp
    PROVIDES Grid GridHeader GridRow GridCell
    REQUIRES Divider SectionHeader SelectionIndicator)

clafi_brick(FpsChart
    SOURCES Diagnostic/Diagnostic.Benchmark.cppm Diagnostic/Diagnostic.FpsChart.cppm)

clafi_brick(Diagnostic
    SOURCES Diagnostic/Diagnostic.Log.cpp
            Diagnostic/Diagnostic.FpsPage.cppm Diagnostic/Diagnostic.FpsPage.cpp
    DEPENDS FpsChart Grids)

if(CLAFI_NO_DIAGNOSTIC)
    set(CLAFI_DIAGNOSTIC OFF)
endif()

function(clafi_visit brick)
    if(brick IN_LIST selected)
        return()
    endif()
    if(NOT brick IN_LIST clafi_bricks)
        message(FATAL_ERROR "Unknown ClaFi brick '${brick}'")
    endif()
    if(brick IN_LIST visiting)
        message(FATAL_ERROR "ClaFi brick dependency cycle: ${visiting};${brick}")
    endif()
    list(APPEND visiting "${brick}")
    foreach(dependency IN LISTS ${brick}_DEPENDS)
        clafi_visit("${dependency}")
    endforeach()
    list(APPEND selected "${brick}")
    set(selected "${selected}" PARENT_SCOPE)
endfunction()

function(clafi_element_ids result)
    set(ids "")
    foreach(token IN LISTS ARGN)
        list(APPEND ids "ElementId{ L\"${token}\" }")
    endforeach()
    list(JOIN ids ", " values)
    set(${result} "${values}" PARENT_SCOPE)
endfunction()

function(clafi_select selection output)
    set(roots "")
    if(EXISTS "${selection}")
        file(STRINGS "${selection}" roots)
    endif()
    if(CLAFI_DIAGNOSTIC)
        list(APPEND roots Diagnostic)
    endif()
    set(selected "")
    set(visiting "")
    foreach(root IN LISTS roots)
        string(STRIP "${root}" root)
        if(NOT root STREQUAL "")
            clafi_visit("${root}")
        endif()
    endforeach()

    if("Diagnostic" IN_LIST selected AND NOT CLAFI_DIAGNOSTIC)
        message(FATAL_ERROR "The diagnostic window requires CLAFI_DIAGNOSTIC to be enabled for the build")
    endif()

    set(sources "${clafi_application_source}")
    set(elements "")
    foreach(brick IN LISTS selected)
        list(APPEND sources ${${brick}_units})
        if(${brick}_PROVIDES OR ${brick}_REQUIRES)
            clafi_element_ids(provided ${${brick}_PROVIDES})
            clafi_element_ids(required ${${brick}_REQUIRES})
            string(APPEND elements
                "            {\n"
                "                .owner = L\"${brick}\",\n"
                "                .provided = { ${provided} },\n"
                "                .required = { ${required} },\n"
                "            },\n")
        endif()
    endforeach()
    file(CONFIGURE OUTPUT "${output}/ClaFi.BrickElements.h" CONTENT "${elements}" @ONLY)
    set(clafi_selected_sources "${sources}" PARENT_SCOPE)
endfunction()

function(clafi_application target directory)
    set(selection "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/${target}.bricks.txt")
    file(GLOB selection_file CONFIGURE_DEPENDS "${selection}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${selection_file})
    set(output "${CMAKE_CURRENT_BINARY_DIR}/bricks/${target}")
    clafi_select("${selection}" "${output}")
    target_include_directories(${target} PRIVATE "${output}")
    set(modules "")
    foreach(source IN LISTS clafi_selected_sources)
        if(source MATCHES "[.]cppm$")
            list(APPEND modules "${source}")
        else()
            target_sources(${target} PRIVATE "${source}")
        endif()
    endforeach()
    if(modules)
        target_sources(${target} PRIVATE FILE_SET bricks TYPE CXX_MODULES
            BASE_DIRS "${CMAKE_CURRENT_FUNCTION_LIST_DIR}" FILES ${modules})
    endif()
endfunction()

if(CMAKE_SCRIPT_MODE_FILE)
    clafi_select("${CLAFI_SELECTION}" "${CLAFI_OUTPUT}")
    list(JOIN clafi_selected_sources "\n" sources)
    file(CONFIGURE OUTPUT "${CLAFI_OUTPUT}/Sources.txt" CONTENT "${sources}\n" @ONLY)
endif()
