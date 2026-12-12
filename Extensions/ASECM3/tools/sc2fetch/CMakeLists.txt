# cmake -S . -B <dir> -DCASCLIB_SRC=<CascLib>/src -DCASCLIB_LIB=<casc.lib>
cmake_minimum_required(VERSION 3.16)
project(sc2fetch CXX)
add_executable(sc2fetch main.cpp)
target_include_directories(sc2fetch PRIVATE ${CASCLIB_SRC})
target_compile_definitions(sc2fetch PRIVATE CASCLIB_NO_AUTO_LINK_LIBRARY)
target_link_libraries(sc2fetch PRIVATE ${CASCLIB_LIB} wininet)
