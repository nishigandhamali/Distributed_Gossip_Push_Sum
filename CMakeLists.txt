cmake_minimum_required(VERSION 3.16)
project(distributed_gossip_sim LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(distributed_gossip_sim src/main.cpp)

target_compile_options(distributed_gossip_sim PRIVATE -O2 -Wall -Wextra -pedantic)
