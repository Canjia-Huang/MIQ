set(mesh "${CMAKE_CURRENT_LIST_DIR}/../data/fandisk.geogram")
set(expected_faces 12946)
set(output "${CMAKE_CURRENT_BINARY_DIR}/smoke")
file(MAKE_DIRECTORY "${output}")
set(field "${output}/fandisk_miq.fra")
set(first "${output}/fandisk.obj")
set(second "${output}/reloaded.obj")
set(optimized "${output}/optimized/fandisk.obj")
file(REMOVE "${field}" "${first}" "${second}" "${optimized}")

execute_process(
    COMMAND "${CLI}" --in-mesh "${mesh}" --out-mesh "${output}" --out-cross "${output}"
    COMMAND_ERROR_IS_FATAL ANY
)
file(STRINGS "${field}" frames)
list(LENGTH frames count)
if(NOT count EQUAL expected_faces)
    message(FATAL_ERROR "Expected ${expected_faces} frames, got ${count}")
endif()

execute_process(
    COMMAND "${CLI}" --in-mesh "${mesh}" --in-cross "${field}" -s 40 --out-mesh "${second}"
    COMMAND_ERROR_IS_FATAL ANY
)
execute_process(
    COMMAND "${OPTIMIZED}" -i "${mesh}" -f "${field}" -o "${output}/optimized/"
    COMMAND_ERROR_IS_FATAL ANY
)
foreach(obj IN ITEMS "${first}" "${second}" "${optimized}")
    file(STRINGS "${obj}" uv REGEX "^vt [-+0-9.eE]+ [-+0-9.eE]+")
    file(STRINGS "${obj}" faces REGEX "^f [0-9]+/[0-9]+ [0-9]+/[0-9]+ [0-9]+/[0-9]+")
    list(LENGTH faces count)
    if(NOT uv OR NOT count EQUAL expected_faces)
        message(FATAL_ERROR "Expected UV coordinates and ${expected_faces} textured triangles in ${obj}")
    endif()
endforeach()

file(WRITE "${output}/short.fra" "1 0 0 0 1 0\n")
execute_process(
    COMMAND "${CLI}" --in-mesh "${mesh}" --in-cross "${output}/short.fra"
    RESULT_VARIABLE result
)
if(NOT result STREQUAL "1")
    message(FATAL_ERROR "Expected a clean failure for an incomplete field, got ${result}")
endif()
