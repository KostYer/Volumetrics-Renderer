# Scope optimized-vendor flags to this directory. Project/learner Debug targets
# retain /Od and /RTC1, which cannot be combined with MSVC optimization.
if(MSVC)
    string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REGEX REPLACE "/O(d|b0)" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
endif()

add_library(mikktspace STATIC mikktspace.c)
target_include_directories(mikktspace SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
if(MSVC)
    target_compile_options(mikktspace PRIVATE /O2)
else()
    target_compile_options(mikktspace PRIVATE -O2)
endif()
