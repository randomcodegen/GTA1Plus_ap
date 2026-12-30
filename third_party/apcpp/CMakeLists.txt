# APCpp and its dependencies as one static 32-bit library for GTA1Plus.asi (apcpp_all.lib)
cmake_minimum_required(VERSION 3.24)
project(apcpp_static LANGUAGES C CXX)

if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "Configure with Visual Studio and -A Win32")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(APCPP_SOURCE_DIR "$ENV{USERPROFILE}/Documents/projects/APCpp" CACHE PATH "randomcodegen/APCpp checkout")
if(NOT EXISTS "${APCPP_SOURCE_DIR}/Archipelago.h" OR NOT EXISTS "${APCPP_SOURCE_DIR}/IXWebSocket/CMakeLists.txt")
    message(FATAL_ERROR "Set APCPP_SOURCE_DIR to a recursive clone of randomcodegen/APCpp")
endif()
set(BUNDLED_JSONCPP ON CACHE BOOL "" FORCE)
add_subdirectory("${APCPP_SOURCE_DIR}" apcpp EXCLUDE_FROM_ALL)

add_library(apcpp STATIC "${APCPP_SOURCE_DIR}/Archipelago.cpp")
target_link_libraries(apcpp PUBLIC ixwebsocket jsoncpp_static)

# one library for the vcxproj, so it needs no list of dependency names
set(parts apcpp ixwebsocket jsoncpp_static)
foreach(t mbedtls mbedx509 mbedcrypto zlibstatic)
    if(TARGET ${t})
        list(APPEND parts ${t})
    endif()
endforeach()
set(files "")
foreach(t ${parts})
    list(APPEND files "$<TARGET_FILE:${t}>")
endforeach()
set(out "${CMAKE_BINARY_DIR}/$<CONFIG>/apcpp_all.lib")
add_custom_target(apcpp_all ALL
    COMMAND "${CMAKE_AR}" /NOLOGO "/OUT:${out}" ${files}
    DEPENDS ${parts}
    COMMENT "Merging ${parts} into apcpp_all.lib")
