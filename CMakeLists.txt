# Versão mínima do CMake necessária.
cmake_minimum_required(VERSION 3.21)

# Nome do projeto e linguagem utilizada.
project(CalcRender LANGUAGES CXX)

# Utiliza o padrão C++17.
set(CMAKE_CXX_STANDARD 17)

# Exige suporte ao padrão escolhido.
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Evita extensões específicas de um compilador.
set(CMAKE_CXX_EXTENSIONS OFF)

# Bibliotecas necessárias.
find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(GLEW REQUIRED)
find_package(glm CONFIG REQUIRED)

include(FetchContent)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9b
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(CalcRenderUI STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl2.cpp
)
target_include_directories(CalcRenderUI PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(CalcRenderUI PUBLIC OpenGL::GL glfw)

# Cria o executável
add_executable(CalcRender main.cpp)

# Associa as bibliotecas ao executável.
target_link_libraries(CalcRender PRIVATE OpenGL::GL glfw GLEW::GLEW glm::glm CalcRenderUI)
