cmake_minimum_required(VERSION 3.22.1)
project(terra LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "TERRA faqat arm64-v8a uchun (hozir: ${ANDROID_ABI})")
endif()

# GLOB ISHLATILMAYDI: fayl yo'qolsa jim o'tib ketmasin.
set(TERRA_SOURCES
    main.cpp
    core/JobSystem.cpp
    physics/PhysicsWorld.cpp
    assets/TextureLoader.cpp
    assets/ModelLoader.cpp
    assets/AssetManager.cpp
    renderer/DebugText.cpp
    renderer/ShadowMap.cpp
    renderer/PostProcessor.cpp
    renderer/Renderer.cpp
    platform/AndroidPlatform.cpp
)
set(TERRA_HEADERS
    core/Logger.h
    core/Memory.h
    core/JobSystem.h
    math/TerraMath.h
    ecs/ECS.h
    physics/Collider.h
    physics/RigidBody.h
    physics/Raycast.h
    physics/PhysicsWorld.h
    assets/TextureLoader.h
    assets/ModelLoader.h
    assets/AssetManager.h
    renderer/GLUtils.h
    renderer/DebugText.h
    renderer/ShadowMap.h
    renderer/PostProcessor.h
    renderer/Renderer.h
    platform/AndroidPlatform.h
)
foreach(f ${TERRA_SOURCES} ${TERRA_HEADERS})
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${f}")
        message(FATAL_ERROR "TERRA: manba fayl YO'Q -> ${f}\nLoyiha to'liq ko'chirilmagan. APK kichik chiqadi va ilova yopiladi.")
    endif()
endforeach()
list(LENGTH TERRA_SOURCES TERRA_N)
message(STATUS "TERRA: ${TERRA_N} ta .cpp fayl topildi (aniq ro'yxat)")

set(GLUE_DIR ${ANDROID_NDK}/sources/android/native_app_glue)
if(NOT EXISTS "${GLUE_DIR}/android_native_app_glue.c")
    message(FATAL_ERROR "TERRA: native_app_glue topilmadi: ${GLUE_DIR}")
endif()
add_library(native_app_glue STATIC ${GLUE_DIR}/android_native_app_glue.c)
target_include_directories(native_app_glue PUBLIC ${GLUE_DIR})

# Target nomi 'terra' -> libterra.so -> manifest android.app.lib_name="terra"
add_library(terra SHARED ${TERRA_SOURCES})
target_include_directories(terra PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${GLUE_DIR})
target_compile_options(terra PRIVATE -O3 -fno-exceptions -fno-rtti -ffast-math -funroll-loops -Wall -Wno-unused-parameter)
target_compile_definitions(terra PRIVATE TERRA_ANDROID=1)
target_link_options(terra PRIVATE "-Wl,-z,max-page-size=16384" "-Wl,--build-id=sha1")

find_library(LOG_LIB log)
find_library(ANDROID_LIB android)
find_library(EGL_LIB EGL)
find_library(GLES_LIB GLESv3)
target_link_libraries(terra native_app_glue ${LOG_LIB} ${ANDROID_LIB} ${EGL_LIB} ${GLES_LIB})

add_custom_command(TARGET terra POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "TERRA BUILD OK -> $<TARGET_FILE:terra>"
    COMMAND ${CMAKE_COMMAND} -E ls -l "$<TARGET_FILE:terra>"
    VERBATIM)
