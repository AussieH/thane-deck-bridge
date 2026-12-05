cmake_minimum_required(VERSION 3.28)

project(ThaneDeckBridge VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

option(THANE_BUILD_PLUGIN "Build the SKSE plugin (needs CommonLibSSE-NG)" ON)
option(THANE_BUILD_TESTS "Build the core tests" ON)

add_library(deck_core STATIC
	src/core/BridgeFiles.cpp
	src/core/Command.cpp
	src/core/Json.cpp
	src/core/Timing.cpp
	src/core/Worker.cpp
)
target_include_directories(deck_core PUBLIC src)
target_compile_definitions(deck_core PUBLIC UNICODE _UNICODE)
target_compile_options(deck_core PRIVATE /W4 /permissive- /utf-8 /Zc:preprocessor)
target_link_libraries(deck_core PUBLIC shell32 ole32)

if(THANE_BUILD_TESTS)
	enable_testing()
	add_executable(core_tests tests/core_tests.cpp src/skyrim/StateJson.cpp)
	target_link_libraries(core_tests PRIVATE deck_core)
	target_compile_options(core_tests PRIVATE /W4 /permissive- /utf-8)
	add_test(NAME core_tests COMMAND core_tests)
endif()

if(THANE_BUILD_PLUGIN)

	include(FetchContent)
	set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
	set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
	set(ENABLE_SKYRIM_SE ON CACHE BOOL "" FORCE)
	set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
	FetchContent_Declare(
		CommonLibSSE
		GIT_REPOSITORY https://github.com/alandtse/CommonLibVR.git
		GIT_TAG 94faaed0c60eddd8347767f2d4d29a97c93bde8c
		EXCLUDE_FROM_ALL
	)
	FetchContent_MakeAvailable(CommonLibSSE)

	if(NOT COMMAND add_commonlibsse_plugin)
		include("${commonlibsse_SOURCE_DIR}/cmake/CommonLibSSE.cmake")
	endif()

	add_commonlibsse_plugin(ThaneDeckBridge
		NAME "ThaneDeckBridge"
		AUTHOR "TeaTime"
		EMAIL "support@teatimeservers.ca"
		VERSION ${PROJECT_VERSION}
		USE_ADDRESS_LIBRARY
		SOURCES
			src/skyrim/main.cpp
			src/skyrim/Bridge.cpp
			src/skyrim/Commands.cpp
			src/skyrim/Events.cpp
			src/skyrim/Forms.cpp
			src/skyrim/Reader.cpp
			src/skyrim/SafeCall.cpp
			src/skyrim/StateJson.cpp
	)
	target_link_libraries(ThaneDeckBridge PRIVATE deck_core)
	target_compile_definitions(ThaneDeckBridge PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
	target_compile_options(ThaneDeckBridge PRIVATE /W4 /permissive- /utf-8 /Zc:preprocessor /EHsc)
	target_precompile_headers(ThaneDeckBridge PRIVATE src/skyrim/PCH.h)
	set_source_files_properties(src/skyrim/SafeCall.cpp src/skyrim/StateJson.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
	set_target_properties(ThaneDeckBridge PROPERTIES OUTPUT_NAME "ThaneDeckBridge")
endif()
