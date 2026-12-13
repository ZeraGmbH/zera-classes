file(GLOB SOURCES
    *.cpp
    tasks/*.cpp
    )

file(GLOB HEADER
    *.h
    tasks/*.h
    )

add_library(channel-range-observer SHARED
    ${SOURCES}
    ${HEADER}
)

target_link_libraries(channel-range-observer
    PUBLIC
    ${QTX}::Core
    module-service-interfaces
    Zera::VfStorage
    Zera::service-interfaces
    Zera::service-interface-tasks
    # ask linker to help us finding unresolved symbols
    "-Wl,--no-undefined"
)

target_include_directories(channel-range-observer
    PUBLIC
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/zera-classes/channel-range-observer>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/tasks>
    )

set_target_properties(channel-range-observer PROPERTIES VERSION ${PROJECT_VERSION})
set_target_properties(channel-range-observer PROPERTIES SOVERSION ${PROJECT_VERSION_MAJOR})

export(TARGETS channel-range-observer NAMESPACE Zera:: FILE ZeraClassesTargets.cmake)
install(TARGETS channel-range-observer
    EXPORT ZeraClassesExport
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

install(
    FILES ${HEADER}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/zera-classes/channel-range-observer
    )
