# debhelper handles these files itself for dpkg-buildpackage.
if(NOT CPACK_GENERATOR STREQUAL "DEB" OR "$ENV{DESTDIR}" STREQUAL "")
    message(FATAL_ERROR "Use the package target to stage a Debian binary package.")
endif()

set(CMAKE_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS ${CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS})
function(install_gzip source directory name)
    set(output "${CPACK_TOPLEVEL_DIRECTORY}/${name}.gz")
    execute_process(COMMAND gzip -9nc "${CMAKE_CURRENT_LIST_DIR}/../debian/${source}"
                    OUTPUT_FILE "${output}" RESULT_VARIABLE status)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "Could not compress ${source}: ${status}")
    endif()
    file(INSTALL "${output}"
         DESTINATION "${CPACK_PACKAGING_INSTALL_PREFIX}/share/${directory}"
         FILE_PERMISSIONS OWNER_READ OWNER_WRITE GROUP_READ WORLD_READ)
endfunction()

install_gzip(stecknetz.1 man/man1 stecknetz.1)
install_gzip(changelog doc/stecknetz changelog)
