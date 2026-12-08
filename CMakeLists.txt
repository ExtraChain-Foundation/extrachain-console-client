cmake_minimum_required(VERSION 3.20)

project(extrachain-console LANGUAGES C CXX VERSION 1.0)

if(MSVC)
    add_compile_definitions(WIN32 _WINDOWS)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
endif()

set(EXTRACHAIN_STATIC_BUILD true)
set(EXTRACHAIN_CORE_DIR "${CMAKE_CURRENT_LIST_DIR}/../extrachain-core" CACHE PATH "ExtraChain Core source directory")
set(EXTRACHAIN_BUILD_QT_COMPAT ON CACHE BOOL "" FORCE)
include(${EXTRACHAIN_CORE_DIR}/CMakeLists.txt)
set(RUN_API TRUE)

# include(FetchContent)
# FetchContent_Declare(
#         googletest
#         URL https://github.com/google/googletest/archive/609281088cfefc76f9d0ce82e1ff6c30cc3591e5.zip
# )
# FetchContent_MakeAvailable(googletest)

find_package(Crow CONFIG REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS WebSockets)

set(EXTRACHAIN_CONSOLE_SOURCES
        headers/console/console_manager.h
        headers/console/push_manager.h
        headers/console/console_input.h
        headers/console/console_api.h
        headers/console/consensus_documents.h
        sources/console/console_manager.cpp
        sources/console/push_manager.cpp
        sources/console/console_input.cpp
        sources/console/console_api.cpp
        sources/console/consensus_documents.cpp
        main.cpp
)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Library)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Library)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/Build)

add_executable(extrachain-console
        ${EXTRACHAIN_CONSOLE_SOURCES}
)
set_target_properties(extrachain-console PROPERTIES AUTOMOC ON)

# The committee documents of the test network, installed into a profile that has none
qt_add_resources(extrachain-console "consensus"
    PREFIX "/"
    FILES
        consensus/test-network/activation-manifest.msgpack
        consensus/test-network/governance-policy.msgpack
        consensus/test-network/recovery-policy.msgpack
        consensus/test-network/shadow-config.msgpack
        consensus/test-network/trust-anchor.msgpack
        consensus/test-network/validator-set.msgpack
)

target_include_directories(extrachain-console PUBLIC ${CMAKE_CURRENT_LIST_DIR}/headers ${EXTRACHAIN_CORE_INCLUDES})

# git
execute_process(COMMAND git --git-dir ${CMAKE_CURRENT_LIST_DIR}/.git --work-tree $$PWD describe --always --tags OUTPUT_VARIABLE GIT_COMMIT)
execute_process(COMMAND git --git-dir ${CMAKE_CURRENT_LIST_DIR}/.git --work-tree $$PWD symbolic-ref --short HEAD OUTPUT_VARIABLE GIT_BRANCH)
string(STRIP "${GIT_COMMIT}" GIT_COMMIT)
string(STRIP "${GIT_BRANCH}" GIT_BRANCH)
target_compile_definitions(extrachain-console PRIVATE
        RUN_API="${RUN_API}"
        GIT_COMMIT="${GIT_COMMIT}"
        GIT_BRANCH="${GIT_BRANCH}"
        # Core headers include Boost.Asio; the standalone Asio of Crow conflicts with it.
        CROW_USE_BOOST
)

target_link_libraries(extrachain-console PRIVATE
    Qt6::Core
    Qt6::Network
    Qt6::WebSockets
    extrachain-qt-compat
    Crow::Crow
    asio::asio
)

if(UNIX AND NOT APPLE) # LINUX
    target_link_libraries(extrachain-console PRIVATE stdc++exp backtrace)
endif()

if(WIN32)
    target_compile_definitions(extrachain-console PRIVATE _WIN32_WINNT=0x0A00)
    target_link_libraries(extrachain-console PRIVATE dbghelp)

    get_target_property(QT_QMAKE_EXECUTABLE Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(QT_BINARY_DIRECTORY "${QT_QMAKE_EXECUTABLE}" DIRECTORY)
    find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_BINARY_DIRECTORY}" REQUIRED)
    add_custom_command(TARGET extrachain-console POST_BUILD
        COMMAND "${WINDEPLOYQT_EXECUTABLE}"
            --no-compiler-runtime
            --no-translations
            "$<TARGET_FILE:extrachain-console>"
        COMMENT "Deploying the Qt runtime"
        VERBATIM
    )
endif()

set_property(TARGET extrachain-console PROPERTY POSITION_INDEPENDENT_CODE 1)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

# enable_testing()
# add_subdirectory(Units)
