cmake_minimum_required(VERSION 3.30)
set(dir "${CMAKE_CURRENT_BINARY_DIR}/${PROGRAM}_modes")
file(MAKE_DIRECTORY "${dir}")
set(mesh "${dir}/rectangle.obj")
set(field "${dir}/rectangle.fra")
file(WRITE "${mesh}" "v 0 0 0\nv 3 0 0\nv 3 4 0\nv 0 4 0\nf 1 2 3\nf 1 3 4\n")
file(WRITE "${field}" "1 0 0 0 1 0\n1 0 0 0 1 0\n")
set(inputs -i "${mesh}" -f "${field}" -s 2)

# A constant orthonormal frame on a 3x4 rectangle gives density 2/5.
# Without snapping, det J = (2/5)^2 independently of the chosen quarter turn.
# Compare at CLI print precision. Stretch errors allow solver roundoff.
foreach(mode IN ITEMS seamless grid)
    execute_process(
        COMMAND "${CLI}" ${inputs} --mode ${mode} --align-boundary --align-singular-vertices
        OUTPUT_VARIABLE report COMMAND_ERROR_IS_FATAL ANY
    )
    if(NOT report MATCHES "Minimum Jacobian determinant: 0[.]16\n")
        message(FATAL_ERROR "${mode}: unexpected area scale in ${report}")
    endif()
    foreach(metric IN ITEMS RMS Maximum)
        if(NOT report MATCHES "${metric} stretch error: ([-+0-9.eE]+)\n" OR CMAKE_MATCH_1 GREATER 1e-10)
            message(FATAL_ERROR "${mode}: expected negligible ${metric} stretch error in ${report}")
        endif()
    endforeach()
endforeach()

# Nearest integer side lengths are 1 and 2, so det J = 2/12.
if(PROGRAM STREQUAL "OptimizedMIQ")
    set(options --repair-iterations 0 --distortion-weight 0)
endif()
execute_process(
    COMMAND "${CLI}" ${inputs} --direct-rounding --max-stiffening-iters 0
            --local-iterations 0 ${options} -o "${dir}/nested/result.obj"
    OUTPUT_VARIABLE report COMMAND_ERROR_IS_FATAL ANY
)
if(NOT report MATCHES "Minimum Jacobian determinant: 0[.]166667\n")
    message(FATAL_ERROR "Expected integer grid sizing in ${report}")
endif()

# The two faces meet at a right angle. The shared edge must be counted once.
file(WRITE "${dir}/fold.obj" "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\nf 1 2 3\nf 2 1 4\n")
execute_process(
    COMMAND "${CLI}" --i-mesh "${dir}/fold.obj" --snap-feature 100 --relax-bdy --round-vertices 0 1
    OUTPUT_VARIABLE report COMMAND_ERROR_IS_FATAL ANY
)
if(NOT report MATCHES "Sharp feature edges: 1\n")
    message(FATAL_ERROR "Expected one sharp edge in ${report}")
endif()

file(SHA256 "${mesh}" before)
execute_process(COMMAND "${CLI}" ${inputs} -o "${mesh}" RESULT_VARIABLE result)
file(SHA256 "${mesh}" after)
if(NOT result STREQUAL "1" OR NOT before STREQUAL after)
    message(FATAL_ERROR "Expected a clean refusal to overwrite the input mesh")
endif()
