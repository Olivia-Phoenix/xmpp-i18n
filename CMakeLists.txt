cmake_minimum_required(VERSION 3.16)
project(xmpp_i18n VERSION 0.1.0 LANGUAGES C)
include(GNUInstallDirs)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(XI_WARNINGS "Enable compiler warnings" ON)
option(XI_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(XI_BUILD_TESTS "Build the test suite" ON)

function(xi_enable_warnings target)
    if(XI_WARNINGS)
        if(MSVC)
            target_compile_options(${target} PRIVATE /W4)
        else()
            target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endif()
    if(XI_WARNINGS_AS_ERRORS)
        if(MSVC)
            target_compile_options(${target} PRIVATE /WX)
        else()
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

add_library(xmpp_i18n STATIC
    src/xi_util.c
    src/xi_cp.c
    src/xi_precis.c
    src/xi_idna.c
    src/xi_jid.c
    src/xi_punycode.c
    third_party/utf8proc/utf8proc.c
)
target_include_directories(xmpp_i18n PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_include_directories(xmpp_i18n PRIVATE src third_party/utf8proc)
target_compile_definitions(xmpp_i18n PRIVATE UTF8PROC_STATIC)
xi_enable_warnings(xmpp_i18n)

install(TARGETS xmpp_i18n ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES include/xmpp_i18n.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

if(XI_BUILD_TESTS)
    enable_testing()

    add_executable(test_precis tests/test_precis.c)
    target_link_libraries(test_precis PRIVATE xmpp_i18n)
    add_test(NAME xi_precis COMMAND test_precis)
    xi_enable_warnings(test_precis)

    add_executable(test_precis_table tests/test_precis_table.c)
    target_include_directories(test_precis_table PRIVATE src)
    add_test(NAME xi_precis_table COMMAND test_precis_table)
    xi_enable_warnings(test_precis_table)

    add_executable(test_idna_table tests/test_idna_table.c)
    target_include_directories(test_idna_table PRIVATE src)
    add_test(NAME xi_idna_table COMMAND test_idna_table)
    xi_enable_warnings(test_idna_table)

    add_executable(test_punycode tests/test_punycode.c)
    target_include_directories(test_punycode PRIVATE src)
    target_link_libraries(test_punycode PRIVATE xmpp_i18n)
    add_test(NAME xi_punycode COMMAND test_punycode)
    xi_enable_warnings(test_punycode)

    add_executable(test_idna tests/test_idna.c)
    target_link_libraries(test_idna PRIVATE xmpp_i18n)
    add_test(NAME xi_idna COMMAND test_idna)
    xi_enable_warnings(test_idna)

    add_executable(test_idna_conformance tests/test_idna_conformance.c)
    target_include_directories(test_idna_conformance PRIVATE src)
    target_link_libraries(test_idna_conformance PRIVATE xmpp_i18n)
    add_test(NAME xi_idna_conformance COMMAND test_idna_conformance)
    xi_enable_warnings(test_idna_conformance)

    add_executable(test_jid tests/test_jid.c)
    target_link_libraries(test_jid PRIVATE xmpp_i18n)
    add_test(NAME xi_jid COMMAND test_jid)
    xi_enable_warnings(test_jid)

    add_executable(test_utf8 tests/test_utf8.c)
    target_link_libraries(test_utf8 PRIVATE xmpp_i18n)
    add_test(NAME xi_utf8 COMMAND test_utf8)
    xi_enable_warnings(test_utf8)
endif()
