cmake_minimum_required(VERSION 3.16)

project(stecknetz VERSION 0.1.0
    DESCRIPTION "Network map for HomePlug Powerline adapters"
    HOMEPAGE_URL "https://github.com/silentius/stecknetz"
    LANGUAGES CXX)

find_package(Qt6 6.2 REQUIRED COMPONENTS Network Quick QuickControls2)
set(CMAKE_AUTOMOC ON)

qt_add_executable(stecknetz-discovery src/powerline.cpp)
target_compile_features(stecknetz-discovery PRIVATE cxx_std_17)
target_link_libraries(stecknetz-discovery PRIVATE Qt6::Network)

qt_add_executable(stecknetz
    src/main.cpp src/discovery.cpp src/discovery.h src/fritznames.cpp src/fritznames.h)
target_compile_features(stecknetz PRIVATE cxx_std_17)
target_link_libraries(stecknetz PRIVATE Qt6::Network Qt6::Quick Qt6::QuickControls2)
add_dependencies(stecknetz stecknetz-discovery)
qt_add_resources(stecknetz "icon" PREFIX "/" BASE packaging
    FILES packaging/io.github.silentius.stecknetz.svg)
qt_add_resources(stecknetz "licenses" PREFIX "/"
    FILES LICENSE THIRD_PARTY_NOTICES.txt LICENSES/LGPL-3.0.txt LICENSES/GPL-3.0.txt)

set_source_files_properties(ui/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(ui/NetworkMap.qml PROPERTIES QT_RESOURCE_ALIAS NetworkMap.qml)
set_source_files_properties(ui/Glyph.qml PROPERTIES QT_RESOURCE_ALIAS Glyph.qml)
qt_add_qml_module(stecknetz
    URI Stecknetz
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES ui/Main.qml ui/NetworkMap.qml ui/Glyph.qml
)

# The GUI locates its private discovery helper beside its own executable.
install(TARGETS stecknetz stecknetz-discovery RUNTIME DESTINATION lib/stecknetz)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/launcher")
file(CREATE_LINK ../lib/stecknetz/stecknetz "${CMAKE_CURRENT_BINARY_DIR}/launcher/stecknetz" SYMBOLIC)
install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/launcher/stecknetz" DESTINATION bin)

set(desktop_id io.github.silentius.stecknetz)
install(FILES packaging/${desktop_id}.desktop DESTINATION share/applications)
install(FILES packaging/${desktop_id}.svg DESTINATION share/icons/hicolor/scalable/apps)
install(FILES packaging/${desktop_id}.metainfo.xml DESTINATION share/metainfo)
install(FILES debian/copyright README.md THIRD_PARTY_NOTICES.txt DESTINATION share/doc/stecknetz)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(CPACK_GENERATOR "DEB")
    set(CPACK_PACKAGE_VENDOR "silentius")
    set(CPACK_PACKAGE_CONTACT "silentius <dev@silentius.com>")
    set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
    set(CPACK_DEBIAN_PACKAGE_SECTION "net")
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
    string(CONCAT CPACK_DEBIAN_PACKAGE_DESCRIPTION
        "Discover adapters over Ethernet and group them by Powerline network ID.\n"
        "View device names, MAC addresses and firmware versions.\n"
        "Stecknetz uses Qt 6 under the GNU LGPL version 3.")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    # QML imports, platform plugins and authorization tools are loaded at runtime.
    string(CONCAT CPACK_DEBIAN_PACKAGE_DEPENDS
        "libcap2-bin, pkexec, libqt6svg6, qt6-qpa-plugins, "
        "qml6-module-qtqml-workerscript, qml6-module-qtquick, "
        "qml6-module-qtquick-controls, qml6-module-qtquick-layouts, "
        "qml6-module-qtquick-templates, qml6-module-qtquick-window")
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "fonts-lato, qt6-wayland")
    set(CPACK_STRIP_FILES ON)
    set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
        OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
    set(CPACK_INSTALL_SCRIPTS "${PROJECT_SOURCE_DIR}/packaging/DebianDocs.cmake")
    set(CPACK_SOURCE_GENERATOR "")
    include(CPack)
endif()
