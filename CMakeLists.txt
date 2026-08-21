cmake_minimum_required(VERSION 3.20)
project(vsp-studio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets)
find_package(OpenMP QUIET)

qt_standard_project_setup()

qt_add_executable(vsp-studio
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/core/Project.h
    src/core/Project.cpp
    src/core/VelocityGrid.h
    src/core/VelocityGrid.cpp
    src/core/SegyWriter.h
    src/core/SegyWriter.cpp
    src/core/Section2D.h
    src/core/Section2D.cpp
    src/core/FdSolver2D.h
    src/core/FdSolver2D.cpp
    src/widgets/Viewport3D.h
    src/widgets/Viewport3D.cpp
    src/widgets/InterfaceMapWidget.h
    src/widgets/InterfaceMapWidget.cpp
    src/widgets/GatherWidget.h
    src/widgets/GatherWidget.cpp
    src/widgets/SnapshotWidget.h
    src/widgets/SnapshotWidget.cpp
    src/panels/ModelPanel.h
    src/panels/ModelPanel.cpp
    src/panels/VspPanel.h
    src/panels/VspPanel.cpp
    src/panels/GridPanel.h
    src/panels/GridPanel.cpp
    src/panels/SimPanel.h
    src/panels/SimPanel.cpp
)

target_include_directories(vsp-studio PRIVATE src)

target_link_libraries(vsp-studio PRIVATE
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
)

if(OpenMP_CXX_FOUND)
    target_link_libraries(vsp-studio PRIVATE OpenMP::OpenMP_CXX)
    message(STATUS "OpenMP enabled for FD solver")
endif()

if(WIN32)
    set_target_properties(vsp-studio PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

# ---- 独立自测（不依赖 GUI）：ctest --test-dir build --output-on-failure ----
enable_testing()
add_executable(vsp-selftest
    test/selftest.cpp
    src/core/FdSolver2D.h
    src/core/FdSolver2D.cpp
    src/core/SegyWriter.h
    src/core/SegyWriter.cpp
    src/core/Project.h
    src/core/Project.cpp
)
target_include_directories(vsp-selftest PRIVATE src)
target_link_libraries(vsp-selftest PRIVATE Qt6::Core Qt6::Gui)
if(OpenMP_CXX_FOUND)
    target_link_libraries(vsp-selftest PRIVATE OpenMP::OpenMP_CXX)
endif()
add_test(NAME selftest COMMAND vsp-selftest)
