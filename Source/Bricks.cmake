# Each application lists its roots in <target>.bricks.txt, one per line.
# CMake includes this file at configure time. MSBuild runs it before scanning modules.
if(CMAKE_SCRIPT_MODE_FILE)
    cmake_minimum_required(VERSION 3.20)
endif()
include_guard(DIRECTORY)

set(clafi_application_source "${CMAKE_CURRENT_LIST_DIR}/Application/Application.Bricks.cpp")

macro(clafi_brick name)
    cmake_parse_arguments(${name} "LIBRARY;COMMON" "" "SOURCES;DEPENDS;PROVIDES;REQUIRES" ${ARGN})
    if(${name}_UNPARSED_ARGUMENTS OR ${name}_KEYWORDS_MISSING_VALUES
        OR (NOT ${name}_SOURCES AND (${name}_LIBRARY OR NOT ${name}_PROVIDES))
        OR "${name}" STREQUAL "Console" OR "${name}" IN_LIST clafi_bricks)
        message(FATAL_ERROR "Invalid or duplicate ClaFi brick '${name}'")
    endif()
    list(APPEND clafi_bricks "${name}")
    if(${name}_COMMON)
        list(APPEND clafi_common_bricks ${name})
    endif()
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

clafi_brick(Windows COMMON
    PROVIDES Dialog DialogTitle Menu Tooltip:TooltipPadding Dropdown)

clafi_brick(Containers COMMON
    PROVIDES Page Tab Section SectionHeader Expander Field ToolBar Divider)

clafi_brick(Buttons COMMON
    PROVIDES Button ToolButton ListItem SelectionIndicator:FixedSquare HoverIndicator:FixedSquare)

clafi_brick(Text COMMON
    PROVIDES TextBox SelectedText FoundText)

clafi_brick(Sliders COMMON
    PROVIDES Slider ScrollBar ScrollButton:SquareMinimum ScrollThumb)

clafi_brick(Callouts COMMON
    PROVIDES InfoCallout QuestionCallout WarningCallout ErrorCallout OkCallout)

clafi_brick(Grids LIBRARY
    SOURCES Controls/Grids/*.cppm Controls/Grids/*.cpp
    PROVIDES Grid GridHeader GridRow GridCell
    REQUIRES Divider SectionHeader SelectionIndicator)

clafi_brick(Syntax LIBRARY
    SOURCES Y-Core/Syntax/*.cppm Y-Core/Syntax/*.cpp)

# Article text and the editor share a style even when the editor controls are absent.
clafi_brick(CodeBlockStyle PROVIDES CodeBlock)

clafi_brick(Article
    SOURCES Controls/Controls.DoDont.cppm Controls/Controls.DoDont.cpp
    DEPENDS CodeBlockStyle
    PROVIDES Do Dont
    REQUIRES CodeBlock)

clafi_brick(CodeEditor LIBRARY
    SOURCES Controls/Controls.CodeBox.cppm Controls/Controls.CodeBox.cpp
            Controls/Controls.CodeBlock.cppm Controls/Controls.CodeBlock.cpp
    DEPENDS Syntax CodeBlockStyle
    REQUIRES TextBox Tooltip CodeBlock)

clafi_brick(HexView LIBRARY
    SOURCES Controls/Controls.HexView.cppm Controls/Controls.HexView.cpp
    REQUIRES SelectedText)

clafi_brick(Browser LIBRARY
    SOURCES Controls/Browser/*.cppm Controls/Browser/*.cpp
    REQUIRES ToolButton Button Page ToolBar)

clafi_brick(DocumentPages LIBRARY
    SOURCES Controls/Documents/Documents.Application.cppm
            Controls/Documents/Documents.BasePage.cppm
            Controls/Documents/Documents.Browser.cppm Controls/Documents/Documents.Browser.cpp
            Controls/Documents/Documents.HomePage.cppm Controls/Documents/Documents.HomePage.cpp
            Controls/Documents/Documents.Page.cppm Controls/Documents/Documents.Page.cpp
            Controls/Documents/Documents.Utils.cppm Controls/Documents/Documents.Utils.cpp
            Controls/Documents/Documents_Facade.cppm
    DEPENDS Browser
    REQUIRES Dialog ToolBar Page Section Menu Button)

clafi_brick(PathArt LIBRARY
    SOURCES PathArt/*.cppm PathArt/*.cpp
            PathArt/Effects/*.cppm PathArt/Effects/*.cpp
            PathArt/Scenes/*.cppm PathArt/Scenes/*.cpp
            PathArt/Scenes/*/*.cppm PathArt/Scenes/*/*.cpp
            PathArt/Sprites/*.cppm PathArt/Sprites/*.cpp
            PathArt/Themes/*.cppm)

clafi_brick(PathArtControls
    SOURCES PathArt/Controls/*.cppm PathArt/Controls/*.cpp
    DEPENDS PathArt
    REQUIRES ToolButton Divider)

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

function(clafi_library_dependencies brick result)
    set(libraries "")
    foreach(dependency IN LISTS ${brick}_DEPENDS)
        if(${dependency}_PROVIDES AND NOT ${dependency}_SOURCES)
            continue()
        endif()
        if(NOT ${dependency}_LIBRARY)
            message(FATAL_ERROR "ClaFi library '${brick}' needs a library for '${dependency}'")
        endif()
        list(APPEND libraries "ClaFi${dependency}")
    endforeach()
    set(${result} "${libraries}" PARENT_SCOPE)
endfunction()

function(clafi_element_field field)
    set(ids "")
    foreach(token IN LISTS ARGN)
        if(field STREQUAL "provided" AND token MATCHES "^([^:]+):(FixedSquare|SquareMinimum|TooltipPadding)$")
            list(APPEND ids "ElementDescriptor{ ElementId{ L\"${CMAKE_MATCH_1}\" }, ElementMetricsRule::${CMAKE_MATCH_2} }")
        elseif(token MATCHES "[:\"\\\\]")
            message(FATAL_ERROR "Invalid element declaration '${token}'")
        else()
            list(APPEND ids "ElementId{ L\"${token}\" }")
        endif()
    endforeach()
    if(ids)
        list(JOIN ids ", " values)
        set(${field}_field "                .${field} = { ${values} },\n" PARENT_SCOPE)
    else()
        set(${field}_field "" PARENT_SCOPE)
    endif()
endfunction()

function(clafi_resolve selection)
    set(roots "")
    if(EXISTS "${selection}")
        file(STRINGS "${selection}" roots)
        list(TRANSFORM roots STRIP)
    endif()
    if("Console" IN_LIST roots)
        list(REMOVE_ITEM roots Console)
    else()
        if(CLAFI_DIAGNOSTIC)
            list(APPEND roots Diagnostic)
        endif()
        list(APPEND roots ${clafi_common_bricks})
    endif()
    set(selected "")
    set(visiting "")
    foreach(root IN LISTS roots)
        if(NOT root STREQUAL "")
            clafi_visit("${root}")
        endif()
    endforeach()

    if("Diagnostic" IN_LIST selected AND NOT CLAFI_DIAGNOSTIC)
        message(FATAL_ERROR "The diagnostic window requires CLAFI_DIAGNOSTIC to be enabled for the build")
    endif()

    set(selected "${selected}" PARENT_SCOPE)
endfunction()

function(clafi_declarations result)
    set(elements "")
    foreach(brick IN LISTS ARGN)
        if(${brick}_PROVIDES OR ${brick}_REQUIRES)
            clafi_element_field(provided ${${brick}_PROVIDES})
            clafi_element_field(required ${${brick}_REQUIRES})
            string(APPEND elements
                "            {\n"
                "                .owner = L\"${brick}\",\n"
                "${provided_field}${required_field}"
                "            },\n")
        endif()
    endforeach()
    set(${result} "${elements}" PARENT_SCOPE)
endfunction()

# Only the editor requests a catalog. None of these selections adds compilation units.
function(clafi_catalog manifest output)
    get_filename_component(directory "${manifest}" DIRECTORY)
    file(STRINGS "${manifest}" selections)
    clafi_declarations(all ${clafi_bricks})
    set(catalog "        add(L\"All styles\", {\n${all}        });\n")
    foreach(file IN LISTS selections)
        get_filename_component(path "${directory}/${file}" ABSOLUTE)
        if(NOT EXISTS "${path}")
            message(FATAL_ERROR "Missing catalog selection '${file}'")
        endif()
        if(NOT CMAKE_SCRIPT_MODE_FILE)
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
        endif()
        get_filename_component(name "${file}" NAME_WE)
        clafi_resolve("${path}")
        clafi_declarations(elements ${selected})
        string(APPEND catalog "        add(L\"${name}\", {\n${elements}        });\n")
    endforeach()
    file(CONFIGURE OUTPUT "${output}/ClaFi.StyleCatalog.h" CONTENT "${catalog}" @ONLY)
endfunction()

function(clafi_select selection output)
    clafi_resolve("${selection}")
    set(sources "${clafi_application_source}")
    set(libraries "")
    foreach(brick IN LISTS selected)
        if(${brick}_LIBRARY)
            list(APPEND libraries "ClaFi${brick}")
        else()
            list(APPEND sources ${${brick}_units})
        endif()
    endforeach()
    clafi_declarations(elements ${selected})
    file(CONFIGURE OUTPUT "${output}/ClaFi.BrickElements.h" CONTENT "${elements}" @ONLY)
    string(REGEX REPLACE "[.]bricks[.]txt$" ".catalog.txt" manifest "${selection}")
    if(NOT manifest STREQUAL selection AND EXISTS "${manifest}")
        clafi_catalog("${manifest}" "${output}")
    endif()
    set(clafi_selected_libraries "${libraries}" PARENT_SCOPE)
    set(clafi_selected_sources "${sources}" PARENT_SCOPE)
endfunction()

function(clafi_add_units target visibility)
    set(modules "")
    foreach(source IN LISTS ARGN)
        if(source MATCHES "[.]cppm$")
            list(APPEND modules "${source}")
        else()
            target_sources(${target} PRIVATE "${source}")
        endif()
    endforeach()
    if(modules)
        target_sources(${target} ${visibility} FILE_SET bricks TYPE CXX_MODULES
            BASE_DIRS "${CMAKE_CURRENT_FUNCTION_LIST_DIR}" FILES ${modules})
    endif()
endfunction()

function(clafi_application target directory)
    set(selection "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/${target}.bricks.txt")
    file(GLOB selection_file CONFIGURE_DEPENDS "${selection}"
        "${CMAKE_CURRENT_SOURCE_DIR}/${directory}/${target}.catalog.txt")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${selection_file})
    set(output "${CMAKE_CURRENT_BINARY_DIR}/bricks/${target}")
    # Platform-free executables cannot link a diagnostic window. ClaFiSelection compiles it.
    get_target_property(target_type ${target} TYPE)
    if(CLAFI_PLATFORM STREQUAL "none" AND target_type STREQUAL "EXECUTABLE")
        set(CLAFI_DIAGNOSTIC OFF)
    endif()
    clafi_select("${selection}" "${output}")

    # An application can expose its modules through a library for other entry points.
    cmake_parse_arguments(PARSE_ARGV 2 app "" "MODULE_LIBRARY" "")
    if(app_MODULE_LIBRARY)
        target_link_libraries(${app_MODULE_LIBRARY} PUBLIC ${clafi_selected_libraries} ClaFi)
        target_link_libraries(${target} PRIVATE ${app_MODULE_LIBRARY})
    else()
        target_link_libraries(${target} PRIVATE ${clafi_selected_libraries} ClaFi)
    endif()
    target_include_directories(${target} PRIVATE "${output}")
    clafi_add_units(${target} PRIVATE ${clafi_selected_sources})
endfunction()

if(CMAKE_SCRIPT_MODE_FILE)
    if(CLAFI_LIBRARY STREQUAL "Common")
        list(APPEND clafi_brick_sources "${clafi_application_source}")
        list(JOIN clafi_brick_sources "\n" exclusions)
        file(CONFIGURE OUTPUT "${CLAFI_OUTPUT}/Excluded.txt" CONTENT "${exclusions}\n" @ONLY)
        return()
    elseif(CLAFI_LIBRARY)
        if(NOT ${CLAFI_LIBRARY}_LIBRARY)
            message(FATAL_ERROR "Unknown ClaFi library '${CLAFI_LIBRARY}'")
        endif()
        set(clafi_selected_sources "${${CLAFI_LIBRARY}_units}")
        clafi_library_dependencies("${CLAFI_LIBRARY}" clafi_selected_libraries)
    else()
        clafi_select("${CLAFI_SELECTION}" "${CLAFI_OUTPUT}")
    endif()
    list(JOIN clafi_selected_libraries "\n" libraries)
    file(CONFIGURE OUTPUT "${CLAFI_OUTPUT}/Libraries.txt" CONTENT "${libraries}" @ONLY)
    list(JOIN clafi_selected_sources "\n" sources)
    file(CONFIGURE OUTPUT "${CLAFI_OUTPUT}/Sources.txt" CONTENT "${sources}\n" @ONLY)
endif()
