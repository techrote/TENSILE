cmake_minimum_required(VERSION 3.29)
project(TensileNative LANGUAGES CXX CUDA)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CUDA_STANDARD 20)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
find_package(CUDAToolkit REQUIRED)
set(SRC "../../src")
add_library(tensile-core STATIC ${SRC}/tensile_press.cpp ${SRC}/sim.cu ${SRC}/scene.cpp ${SRC}/fatal.cpp)
target_compile_options(tensile-core PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:-use_fast_math -Xcompiler=/Zc:preprocessor -Xcompiler=/EHsc>)
target_link_libraries(tensile-core PUBLIC CUDA::cudart_static)
add_executable(tensile-witness ${SRC}/tensile_witness.cpp)
target_link_libraries(tensile-witness PRIVATE tensile-core)
add_executable(tensile-play WIN32 ${SRC}/tensile_view.cpp)
target_link_libraries(tensile-play PRIVATE tensile-core gdi32 user32 shell32 comdlg32)
enable_testing()
add_test(NAME native-sling-press COMMAND tensile-witness)
set_tests_properties(native-sling-press PROPERTIES LABELS GPU)

add_test(NAME native-sling-view COMMAND tensile-play --witness "${CMAKE_CURRENT_BINARY_DIR}/sling-view-witness")
set_tests_properties(native-sling-view PROPERTIES LABELS GPU)

add_test(NAME native-twin-grip-transfer COMMAND tensile-witness --transfer-only)
set_tests_properties(native-twin-grip-transfer PROPERTIES LABELS GPU)

add_test(NAME native-authored-recipe COMMAND tensile-play --recipe-witness "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/dual-net.tensile" "${CMAKE_CURRENT_BINARY_DIR}/authored-recipe-witness")
set_tests_properties(native-authored-recipe PROPERTIES LABELS GPU)

add_test(NAME native-rebound-breach COMMAND tensile-play --rebound-witness "${CMAKE_CURRENT_BINARY_DIR}/rebound-witness")
set_tests_properties(native-rebound-breach PROPERTIES LABELS GPU)

add_test(NAME native-cascade-loadworks COMMAND tensile-play --cascade-witness "${CMAKE_CURRENT_BINARY_DIR}/cascade-witness")
set_tests_properties(native-cascade-loadworks PROPERTIES LABELS GPU)

add_test(NAME native-counterweight-balanceworks COMMAND tensile-play --counterweight-witness "${CMAKE_CURRENT_BINARY_DIR}/counterweight-witness")
set_tests_properties(native-counterweight-balanceworks PROPERTIES LABELS GPU)

add_test(NAME native-gantry-transfer COMMAND tensile-play --crane-witness "${CMAKE_CURRENT_BINARY_DIR}/crane-witness")
set_tests_properties(native-gantry-transfer PROPERTIES LABELS GPU)

add_test(NAME native-two-stage-relay COMMAND tensile-witness relay)
set_tests_properties(native-two-stage-relay PROPERTIES LABELS GPU)
add_test(NAME native-relay-view COMMAND tensile-play --relay-witness "${CMAKE_CURRENT_BINARY_DIR}/relay-witness")
set_tests_properties(native-relay-view PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-interlock COMMAND tensile-witness interlock)
set_tests_properties(native-liftworks-interlock PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-authored COMMAND tensile-witness interlock-recipe
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/liftworks-delayed.tensile"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/liftworks-held.tensile")
set_tests_properties(native-liftworks-authored PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-construction COMMAND tensile-witness interlock-recipe
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/liftworks-raised.tensile"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/liftworks-raised-held.tensile")
set_tests_properties(native-liftworks-construction PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-unretained COMMAND tensile-witness interlock-unretained
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/liftworks-delayed.tensile")
set_tests_properties(native-liftworks-unretained PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-workshop COMMAND tensile-play --workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/liftworks-workshop-witness")
set_tests_properties(native-liftworks-workshop PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-linked-relay COMMAND tensile-witness liftworks-relay)
set_tests_properties(native-liftworks-linked-relay PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-reverse-workshop COMMAND tensile-play --reverse-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/reverse-workshop-witness")
set_tests_properties(native-liftworks-reverse-workshop PROPERTIES LABELS GPU)

add_test(NAME native-liftworks-geometry-workshop COMMAND tensile-play --geometry-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/geometry-workshop-witness")
set_tests_properties(native-liftworks-geometry-workshop PROPERTIES LABELS GPU WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_test(NAME native-liftworks-chute-workshop COMMAND tensile-play --chute-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/chute-workshop-witness")
set_tests_properties(native-liftworks-chute-workshop PROPERTIES LABELS GPU WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_test(NAME native-liftworks-history-workshop COMMAND tensile-play --history-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/history-workshop-witness")
set_tests_properties(native-liftworks-history-workshop PROPERTIES LABELS GPU WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_test(NAME native-liftworks-material-workshop COMMAND tensile-play --material-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/material-workshop-witness")
set_tests_properties(native-liftworks-material-workshop PROPERTIES LABELS GPU WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_test(NAME native-liftworks-inspector-workshop COMMAND tensile-play --inspector-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/inspector-workshop-witness")
set_tests_properties(native-liftworks-inspector-workshop PROPERTIES LABELS GPU WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_test(NAME native-liftworks-placement-workshop COMMAND tensile-play --placement-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/placement-workshop-witness")
set_tests_properties(native-liftworks-placement-workshop PROPERTIES LABELS GPU WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../..")

add_test(NAME native-twin-rebound COMMAND tensile-play --twin-rebound-witness "${CMAKE_CURRENT_BINARY_DIR}/twin-rebound-witness")
set_tests_properties(native-twin-rebound PROPERTIES LABELS GPU)

add_test(NAME native-split-rebound COMMAND tensile-play --split-rebound-witness "${CMAKE_CURRENT_BINARY_DIR}/split-rebound-witness")
set_tests_properties(native-split-rebound PROPERTIES LABELS GPU)

add_test(NAME native-rebound-authored-layout COMMAND tensile-witness rebound-layout
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/rebound-layout.tensile")
set_tests_properties(native-rebound-authored-layout PROPERTIES LABELS GPU)
add_test(NAME native-rebound-authored-coupler COMMAND tensile-witness rebound-coupler
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/rebound-coupled.tensile")
set_tests_properties(native-rebound-authored-coupler PROPERTIES LABELS GPU)
add_test(NAME native-rebound-coupler-view COMMAND tensile-play --recipe-witness
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/rebound-coupled.tensile" "${CMAKE_CURRENT_BINARY_DIR}/rebound-coupler-witness")
set_tests_properties(native-rebound-coupler-view PROPERTIES LABELS GPU)

# Material variants are native gameplay diagnostics; B stock recovery is not yet claimed.
add_test(NAME native-rebound-elastic-soft COMMAND tensile-witness rebound-coupler
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/rebound-elastic-soft.tensile")
set_tests_properties(native-rebound-elastic-soft PROPERTIES LABELS GPU)
add_test(NAME native-rebound-elastic-stiff COMMAND tensile-witness rebound-coupler
    "${CMAKE_CURRENT_SOURCE_DIR}/../../examples/tensile/rebound-elastic-stiff.tensile")
set_tests_properties(native-rebound-elastic-stiff PROPERTIES LABELS GPU)

add_test(NAME native-rebound-workshop COMMAND tensile-play --rebound-workshop-witness "${CMAKE_CURRENT_BINARY_DIR}/rebound-workshop-witness")
set_tests_properties(native-rebound-workshop PROPERTIES LABELS GPU)

add_test(NAME native-rebound-staged-view COMMAND tensile-play --rebound-staged-witness "${CMAKE_CURRENT_BINARY_DIR}/rebound-staged-witness")
set_tests_properties(native-rebound-staged-view PROPERTIES LABELS CPU)
