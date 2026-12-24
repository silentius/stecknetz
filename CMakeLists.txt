cmake_minimum_required(VERSION 3.16)

project(stecknetz LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Network Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(stecknetz-discovery src/powerline.cpp)
target_compile_features(stecknetz-discovery PRIVATE cxx_std_17)
target_link_libraries(stecknetz-discovery PRIVATE Qt6::Network)

qt_add_executable(stecknetz
    src/main.cpp src/discovery.cpp src/discovery.h src/fritznames.cpp src/fritznames.h)
target_compile_features(stecknetz PRIVATE cxx_std_17)
target_link_libraries(stecknetz PRIVATE Qt6::Network Qt6::Quick Qt6::QuickControls2)
add_dependencies(stecknetz stecknetz-discovery)

set_source_files_properties(ui/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(ui/NetworkMap.qml PROPERTIES QT_RESOURCE_ALIAS NetworkMap.qml)
set_source_files_properties(ui/Glyph.qml PROPERTIES QT_RESOURCE_ALIAS Glyph.qml)
qt_add_qml_module(stecknetz
    URI Stecknetz
    QML_FILES ui/Main.qml ui/NetworkMap.qml ui/Glyph.qml
)
