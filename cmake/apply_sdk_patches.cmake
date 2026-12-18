# Applies sdk-patches/*.patch to the downloaded SDK once: a patch that is already in is left alone.
# cmake -DSDK=<sdk folder> -DPATCHES=<patches folder> -P apply_sdk_patches.cmake
file(GLOB patches "${PATCHES}/*.patch")
list(SORT patches)
foreach(p IN LISTS patches)
    execute_process(COMMAND git apply --ignore-whitespace --reverse --check "${p}" WORKING_DIRECTORY "${SDK}"
                    RESULT_VARIABLE already OUTPUT_QUIET ERROR_QUIET)
    if(already EQUAL 0)
        continue()
    endif()
    execute_process(COMMAND git apply --ignore-whitespace "${p}" WORKING_DIRECTORY "${SDK}" RESULT_VARIABLE failed)
    if(failed)
        message(FATAL_ERROR "could not apply ${p} to the SDK in ${SDK}")
    endif()
    message(STATUS "SDK patched: ${p}")
endforeach()
