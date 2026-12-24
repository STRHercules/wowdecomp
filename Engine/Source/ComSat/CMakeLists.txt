file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")
list(FILTER PRIVATE_SOURCES EXCLUDE REGEX "/tests/")

add_library(ComSat STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(ComSat
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(ComSat
    PRIVATE
        opus
)

# Opus codec round trip and the voice packet signature: cmake --build <tree> --target ComSatOpusTest, then run it.
add_executable(ComSatOpusTest EXCLUDE_FROM_ALL
    tests/ComSatOpusTest.cpp
)

target_compile_definitions(ComSatOpusTest PRIVATE _USE_MATH_DEFINES)
target_link_libraries(ComSatOpusTest PRIVATE ComSat opus $<$<PLATFORM_ID:Windows>:ws2_32>)

# Two voice stacks over localhost, no sound card: cmake --build <tree> --target ComSatVoiceLoopTest, then run it.
if (WIN32)
    add_executable(ComSatVoiceLoopTest EXCLUDE_FROM_ALL
        tests/ComSatVoiceLoopTest.cpp
    )

    target_include_directories(ComSatVoiceLoopTest PRIVATE ${CMAKE_SOURCE_DIR}/Engine/Source/SoundEngine/fmodex/src)
    target_link_libraries(ComSatVoiceLoopTest PRIVATE ComSat opus ws2_32)
endif ()
