# If not stated otherwise in this file or this component's license file the
# following copyright and licenses apply:
#
# Copyright 2022 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

include(GoogleTest)

set(PLAYER_ROOT "../../../../")
set(UTESTS_ROOT "../../")
set(EXEC_NAME ContentSecurityManagerTests)

include_directories(${PLAYER_ROOT} ${PLAYER_ROOT}/isobmff ${PLAYER_ROOT}/drm ${PLAYER_ROOT}/downloader ${PLAYER_ROOT}/drm/helper ${PLAYER_ROOT}/drm/ave ${PLAYER_ROOT}/subtitle ${PLAYER_ROOT}/middleware/subtitle)
include_directories(${PLAYER_ROOT}/subtec/libsubtec)
include_directories(${PLAYER_ROOT}/subtec/subtecparser)
include_directories(${PLAYER_ROOT}/playerLogManager)
include_directories(${PLAYER_ROOT}/playerJsonObject)
include_directories(${PLAYER_ROOT}/baseConversion)
include_directories(${PLAYER_ROOT}/playerisobmff)
include_directories(${PLAYER_ROOT}/externals)
include_directories(${PLAYER_ROOT}/externals/contentsecuritymanager)
include_directories(${PLAYER_ROOT}/externals/contentsecuritymanager/IFirebolt)

include_directories(${GTEST_INCLUDE_DIRS})
include_directories(${GMOCK_INCLUDE_DIRS})
include_directories(${GLIB_INCLUDE_DIRS})
include_directories(${GSTREAMER_INCLUDE_DIRS})
include_directories(${LibXml2_INCLUDE_DIRS})
include_directories(${LIBCJSON_INCLUDE_DIRS})
include_directories(SYSTEM ${UTESTS_ROOT}/mocks)
include_directories(${PLAYER_ROOT}/tsb/api)
include_directories(${PLAYER_ROOT}/../)

set(TEST_SOURCES PlayerContentSecurityRun.cpp
		PlayerContentSecurityManagerFun.cpp
		PlayerContentSecurityManagerSes.cpp
	        PlayerMemoryUtilsFun.cpp
		PlayerSecInterfaceFun.cpp)

set(PLAYER_SOURCES ${PLAYER_ROOT}/playerLogManager/PlayerLogManager.cpp
		   ${PLAYER_ROOT}/externals/contentsecuritymanager/ContentSecurityManager.cpp
		   ${PLAYER_ROOT}/externals/contentsecuritymanager/ContentSecurityManagerSession.cpp
	   	   ${PLAYER_ROOT}/externals/contentsecuritymanager/PlayerMemoryUtils.cpp
		   ${PLAYER_ROOT}/externals/contentsecuritymanager/PlayerSecInterface.cpp)

add_executable(${EXEC_NAME}
               ${TEST_SOURCES}
               ${PLAYER_SOURCES})

set_target_properties(${EXEC_NAME} PROPERTIES FOLDER "utests")

if (CMAKE_XCODE_BUILD_SYSTEM)
  # XCode schema target
  xcode_define_schema(${EXEC_NAME})
endif()

if (COVERAGE_ENABLED)
    include(CodeCoverage)
    APPEND_COVERAGE_COMPILER_FLAGS()
endif()

if (CMAKE_PLATFORM_UBUNTU)
    add_definitions(-DUBUNTU)
endif()

target_link_libraries(${EXEC_NAME} fakes -pthread ${GLIB_LINK_LIBRARIES} ${OS_LD_FLAGS} ${GMOCK_LINK_LIBRARIES} ${GTEST_LINK_LIBRARIES})

pkg_check_modules(SESSION_ID_WPE QUIET IMPORTED_TARGET WPEFrameworkCore)
if (SESSION_ID_WPE_FOUND)
	target_link_libraries(${EXEC_NAME} PkgConfig::SESSION_ID_WPE)
	target_compile_definitions(${EXEC_NAME} PRIVATE SESSION_ID_WPE_JSON)
else()
	message(STATUS "WPEFrameworkCore unavailable: session ID JSON tests will skip")
endif()

player_utest_run_add(${EXEC_NAME})
