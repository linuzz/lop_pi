cmake_minimum_required(VERSION 3.16)

project(lop_pi VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# OpenCPN 5.12 no Windows é Win32 e carrega wxmsw32u_*_vc14x.dll com /MD.
if(MSVC)
  add_compile_options(/utf-8)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

option(LOP_BUILD_TESTS "Compila os testes do DR, do NMEA e do ícone" ON)
option(LOP_BUILD_PLUGIN "Compila o plugin OpenCPN lop_pi" ON)

# Catálogo de plugins próprio: o CI dá a cada build um nome de tarball único
# (o OpenCPN guarda tarballs em cache pelo nome) e aponta o tarball-url para a
# release certa (latest ou pr-<N>). Vazios, valem os nomes e a URL de antes.
set(LOP_VERSION_SUFFIX "" CACHE STRING "Sufixo da <version> do metadata (ex.: +pr22.5 num build de PR)")
set(LOP_FILE_SUFFIX "" CACHE STRING "Sufixo do nome do tarball (ex.: .pr22.5 ou .b41)")
set(LOP_TARBALL_BASE_URL "" CACHE STRING "Release que guarda o tarball (padrão: .../releases/download/latest)")
if(LOP_TARBALL_BASE_URL STREQUAL "")
  set(LOP_TARBALL_BASE_URL "https://github.com/linuzz/lop_pi/releases/download/latest")
endif()
if(LOP_FILE_SUFFIX MATCHES "[+ /]")
  message(FATAL_ERROR "LOP_FILE_SUFFIX não pode ter +, espaço ou /: ${LOP_FILE_SUFFIX}")
endif()
set(LOP_PKG_VERSION "${PROJECT_VERSION}${LOP_VERSION_SUFFIX}")

find_package(Python3 COMPONENTS Interpreter REQUIRED)

add_library(lop_core STATIC src/core/toolbar_icon.cpp src/core/dr.cpp src/core/nmea_out.cpp src/core/priority_maps.cpp src/core/lop.cpp src/core/current_fix.cpp)
target_include_directories(lop_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/core")
if(MSVC)
  target_compile_options(lop_core PRIVATE /utf-8 /W4 /EHsc)
else()
  target_compile_options(lop_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(LOP_BUILD_TESTS)
  enable_testing()
  add_executable(lop_tests tests/test_main.cpp tests/test_icon.cpp tests/test_dr.cpp tests/test_nmea.cpp tests/test_override.cpp tests/test_lop.cpp tests/test_current_fix.cpp)
  target_link_libraries(lop_tests PRIVATE lop_core)
  target_compile_definitions(lop_tests PRIVATE LOP_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
  if(MSVC)
    target_compile_options(lop_tests PRIVATE /utf-8 /W4 /EHsc)
  else()
    target_compile_options(lop_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME core COMMAND lop_tests)
  add_test(NAME i18n COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_i18n.py")
  add_test(NAME metadata COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_metadata_encoding.py")
  add_test(NAME menu_parent COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_menu_parent.py")
  add_test(NAME make_catalog COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_make_catalog.py")
endif()

if(LOP_BUILD_PLUGIN)
  if(ANDROID)
    set(LOP_ANDROID_COMMON "" CACHE PATH
        "Raiz do OCPNAndroidCommon, com wxQt estático e libgorp.so da API 1.18")
    if(LOP_ANDROID_COMMON STREQUAL "")
      message(FATAL_ERROR
        "O build Android pede -DLOP_ANDROID_COMMON=<diretório do OCPNAndroidCommon>.")
    endif()
    set(_android_root "${LOP_ANDROID_COMMON}")
    if(EXISTS "${_android_root}/OCPNAndroidCommon-master/wxWidgets/include/wx/wx.h")
      set(_android_root "${_android_root}/OCPNAndroidCommon-master")
    endif()
    if(NOT EXISTS "${_android_root}/wxWidgets/include/wx/wx.h")
      message(FATAL_ERROR "wx/wx.h não está em ${_android_root}/wxWidgets/include")
    endif()
    file(GLOB _wx_setup_dirs "${_android_root}/wxWidgets/libarm64/wx/include/arm-linux-*-static-*")
    if(NOT _wx_setup_dirs)
      message(FATAL_ERROR "setup.h do wxQt estático arm64 não encontrado em ${_android_root}")
    endif()
    list(GET _wx_setup_dirs 0 _wx_setup_dir)
    set(_qt_base "${_android_root}/qt5/build_arm64_O3/qtbase")
    set(_libgorp "${_android_root}/opencpn/API-118/libarm64/libgorp.so")
    if(NOT EXISTS "${_libgorp}")
      message(FATAL_ERROR "libgorp.so arm64 da API 1.18 não está em ${_libgorp}")
    endif()
    foreach(_qt_lib Qt5Core Qt5OpenGL Qt5Widgets Qt5Gui Qt5AndroidExtras)
      if(NOT EXISTS "${_qt_base}/lib/lib${_qt_lib}.so")
        message(FATAL_ERROR "Falta ${_qt_base}/lib/lib${_qt_lib}.so")
      endif()
    endforeach()
  elseif(WIN32)
    set(wxWidgets_USE_UNICODE ON)
    set(wxWidgets_USE_STATIC OFF)
    set(wxWidgets_USE_UNIVERSAL OFF)
    if(NOT wxWidgets_CONFIGURATION)
      set(wxWidgets_CONFIGURATION mswu)
    endif()
  endif()

  if(NOT ANDROID)
    find_package(wxWidgets REQUIRED COMPONENTS core base)
    include(${wxWidgets_USE_FILE})
    find_package(OpenGL REQUIRED)
  endif()

  set(LOP_PLUGIN_SOURCES
      src/lop_pi.cpp
      src/lop_panel.cpp
      src/overlay_draw.cpp
      src/priority_override.cpp)
  if(WIN32)
    list(APPEND LOP_PLUGIN_SOURCES src/lop_pi.rc)
  endif()

  add_library(lop_pi SHARED ${LOP_PLUGIN_SOURCES})
  target_include_directories(lop_pi PRIVATE
                             "${CMAKE_CURRENT_SOURCE_DIR}/src"
                             "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
                             "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api")
  if(ANDROID)
    target_include_directories(lop_pi BEFORE PRIVATE
                               "${CMAKE_CURRENT_SOURCE_DIR}/android/qt_stubs"
                               "${_wx_setup_dir}"
                               "${_android_root}/wxWidgets/include"
                               "${_qt_base}/include"
                               "${_qt_base}/include/QtCore"
                               "${_qt_base}/include/QtGui"
                               "${_qt_base}/include/QtWidgets"
                               "${_qt_base}/include/QtOpenGL"
                               "${_qt_base}/include/QtAndroidExtras")
    target_link_libraries(lop_pi PRIVATE
                          lop_core
                          "${_libgorp}"
                          "${_qt_base}/lib/libQt5Core.so"
                          "${_qt_base}/lib/libQt5OpenGL.so"
                          "${_qt_base}/lib/libQt5Widgets.so"
                          "${_qt_base}/lib/libQt5Gui.so"
                          "${_qt_base}/lib/libQt5AndroidExtras.so"
                          GLESv2
                          EGL
                          log
                          dl
                          z)
    target_compile_definitions(lop_pi PRIVATE
                               LOP_VERSION="${PROJECT_VERSION}"
                               __WXQT__
                               __OCPN__ANDROID__
                               ocpnUSE_GLES
                               ocpnUSE_GL
                               USE_ANDROID_GLES2
                               USE_GLSL
                               QT_WIDGETS_LINUX
                               QT_NO_KEYWORDS)
  else()
    target_link_libraries(lop_pi PRIVATE lop_core ${wxWidgets_LIBRARIES} OpenGL::GL ${CMAKE_DL_LIBS})
    target_compile_definitions(lop_pi PRIVATE LOP_VERSION="${PROJECT_VERSION}")
  endif()

  if(MSVC)
    target_compile_options(lop_pi PRIVATE /utf-8 /W3 /EHsc)
    target_compile_definitions(lop_pi PRIVATE WXUSINGDLL UNICODE _UNICODE MAKING_PLUGIN NOMINMAX)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
      message(FATAL_ERROR "lop_pi para o OpenCPN 5.12 no Windows é Win32. Reconfigure com -A Win32.")
    endif()
    target_link_libraries(lop_pi PRIVATE
                          "${CMAKE_CURRENT_SOURCE_DIR}/libs/opencpn-api/msvc-wx32/opencpn.lib")
    set_target_properties(lop_pi PROPERTIES
                          PREFIX ""
                          OUTPUT_NAME "lop_pi"
                          SUFFIX ".dll")
  elseif(ANDROID)
    target_compile_options(lop_pi PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # libgorp.so exporta a API 1.18 e o wxQt que foi ligado estático nele.
    # Página de 16 KiB: o OpenCPN 5.14 no Android recente carrega o .so assim.
    target_link_options(lop_pi PRIVATE
                        "LINKER:-z,max-page-size=16384"
                        "LINKER:-z,common-page-size=16384")
    set_target_properties(lop_pi PROPERTIES
                          PREFIX "lib"
                          OUTPUT_NAME "lop_pi"
                          NO_SONAME ON
                          SKIP_BUILD_RPATH ON)
  else()
    target_compile_options(lop_pi PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # GetCanvasPixLL, GetDoubleCanvasPixLL, os construtores de opencpn_plugin_* e o restante da API
    # são resolvidos quando o OpenCPN carrega o .so.
    target_link_options(lop_pi PRIVATE "LINKER:--unresolved-symbols=ignore-all")
    set_target_properties(lop_pi PROPERTIES
                          PREFIX "lib"
                          OUTPUT_NAME "lop_pi"
                          NO_SONAME ON
                          SKIP_BUILD_RPATH ON)
  endif()

  if(WIN32 AND wxWidgets_LIB_DIR)
    target_include_directories(lop_pi BEFORE PRIVATE "${wxWidgets_LIB_DIR}/mswu")
  endif()

  # Catálogo gettext opencpn-lop_pi. msgfmt entra quando está no PATH
  # (o job de Linux instala gettext). Sem msgfmt, compile_po.py grava o .mo:
  # o runner Windows do Actions não traz gettext.
  set(LOP_CATALOG "opencpn-lop_pi")
  set(LOP_LOCALE_ROOT "${CMAKE_CURRENT_BINARY_DIR}/locale")
  set(LOP_MO_PT_BR "${LOP_LOCALE_ROOT}/pt_BR/LC_MESSAGES/${LOP_CATALOG}.mo")
  set(LOP_MO_PT "${LOP_LOCALE_ROOT}/pt/LC_MESSAGES/${LOP_CATALOG}.mo")
  add_custom_command(
    OUTPUT "${LOP_MO_PT_BR}" "${LOP_MO_PT}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compile_po.py"
            --po "${CMAKE_CURRENT_SOURCE_DIR}/po/pt_BR.po"
            --catalog "${LOP_CATALOG}"
            --out "${LOP_LOCALE_ROOT}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/po/pt_BR.po"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compile_po.py"
    COMMENT "Compila o catálogo opencpn-lop_pi (pt_BR e pt)"
    VERBATIM)
  add_custom_target(lop_translations DEPENDS "${LOP_MO_PT_BR}" "${LOP_MO_PT}")
  add_dependencies(lop_pi lop_translations)

  if(WIN32)
    set(LOP_TARGET "msvc-wx32")
    set(LOP_TARGET_VERSION "10")
    set(LOP_TARGET_ARCH "x86")
    set(LOP_PKG_NAME "lop_pi-${PROJECT_VERSION}${LOP_FILE_SUFFIX}_${LOP_TARGET}-${LOP_TARGET_VERSION}-${LOP_TARGET_ARCH}")
    set(LOP_TARBALL_URL "${LOP_TARBALL_BASE_URL}/${LOP_PKG_NAME}.tar.gz")
    # O template fica em UTF-8. O metadata empacotado sai em Windows-1252:
    # o OpenCPN 5.12 mostra summary/description com wxString(const char*).
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.utf8.xml" @ONLY)
    set(LOP_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    add_custom_target(package_plugin
      COMMAND "${Python3_EXECUTABLE}"
              "${CMAKE_CURRENT_SOURCE_DIR}/cmake/write_win_metadata.py"
              "${CMAKE_CURRENT_BINARY_DIR}/metadata.utf8.xml"
              "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
              "${LOP_TARBALL_BASE_URL}"
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${LOP_PKG_DIR}"
      COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_CURRENT_BINARY_DIR}/${LOP_PKG_NAME}.tar.gz"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${LOP_PKG_DIR}/${LOP_PKG_NAME}/plugins/lop_pi/data"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:lop_pi>"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/plugins/lop_pi.dll"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar.svg"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/plugins/lop_pi/data/toolbar.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_rollover.svg"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/plugins/lop_pi/data/toolbar_rollover.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_toggled.svg"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/plugins/lop_pi/data/toolbar_toggled.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/metadata.xml"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E copy "${LOP_MO_PT_BR}"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES/${LOP_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E copy "${LOP_MO_PT}"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt/LC_MESSAGES/${LOP_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E chdir "${LOP_PKG_DIR}"
              ${CMAKE_COMMAND} -E tar "cfz" "${CMAKE_CURRENT_BINARY_DIR}/${LOP_PKG_NAME}.tar.gz"
              --format=gnutar "${LOP_PKG_NAME}"
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS lop_pi
      COMMENT "Gera o tarball do Plugin Manager (${LOP_PKG_NAME}.tar.gz)"
      VERBATIM)
    add_dependencies(package_plugin lop_translations)
  else()
    if(ANDROID)
      # O OpenCPN Android arm64 compara estes três campos. target-version 16
      # é o valor que o app grava, não a API do NDK (o toolchain é API 21).
      set(LOP_TARGET "android-arm64")
      set(LOP_TARGET_VERSION "16")
      set(LOP_TARGET_ARCH "arm64")
    else()
    # O OpenCPN 5.12 no Ubuntu 24.04 grava PKG_TARGET como ubuntu-${ARCH}
    # (ubuntu-x86_64). O infixo -wx32 só entra no Ubuntu 22.04. O Flatpak
    # oficial do Flathub usa flatpak-x86_64 e a runtime-version do manifesto
    # (25.08 nesta entrega). Os três valores são os que o Importar plugin
    # compara; um build Flatpak ou de outra distro sobrescreve na linha do cmake.
    set(LOP_TARGET "ubuntu-x86_64" CACHE STRING
        "Alvo do Plugin Manager no Linux (ubuntu-x86_64 ou flatpak-x86_64)")
    set(LOP_TARGET_VERSION "24.04" CACHE STRING
        "Versão do alvo Linux (24.04 no Ubuntu nativo, 25.08 no Flatpak oficial)")
    set(LOP_TARGET_ARCH "x86_64" CACHE STRING
        "Arquitetura do alvo Linux")
    if(LOP_TARGET STREQUAL "" OR LOP_TARGET_VERSION STREQUAL "" OR LOP_TARGET_ARCH STREQUAL "")
      message(FATAL_ERROR "LOP_TARGET, LOP_TARGET_VERSION e LOP_TARGET_ARCH não podem ser vazios.")
    endif()
    endif()
    set(LOP_PKG_NAME "lop_pi-${PROJECT_VERSION}${LOP_FILE_SUFFIX}_${LOP_TARGET}-${LOP_TARGET_VERSION}-${LOP_TARGET_ARCH}")
    set(LOP_TARBALL_URL "${LOP_TARBALL_BASE_URL}/${LOP_PKG_NAME}.tar.gz")
    # O metadata Linux fica em UTF-8. O conversor Windows-1252 é só do tarball Win32:
    # no Linux o OpenCPN lê o resumo na locale UTF-8.
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/metadata.xml.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml" @ONLY)
    set(LOP_PKG_DIR "${CMAKE_CURRENT_BINARY_DIR}/package")
    set(LOP_DATA_DIR "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/opencpn/plugins/lop_pi/data")
    add_custom_target(package_plugin
      COMMAND ${CMAKE_COMMAND} -E rm -rf "${LOP_PKG_DIR}"
      COMMAND ${CMAKE_COMMAND} -E rm -f "${CMAKE_CURRENT_BINARY_DIR}/${LOP_PKG_NAME}.tar.gz"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${LOP_PKG_DIR}/${LOP_PKG_NAME}/lib/opencpn"
      COMMAND ${CMAKE_COMMAND} -E make_directory "${LOP_DATA_DIR}"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E make_directory
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt/LC_MESSAGES"
      COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:lop_pi>"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/lib/opencpn/$<TARGET_FILE_NAME:lop_pi>"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar.svg"
              "${LOP_DATA_DIR}/toolbar.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_rollover.svg"
              "${LOP_DATA_DIR}/toolbar_rollover.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/data/toolbar_toggled.svg"
              "${LOP_DATA_DIR}/toolbar_toggled.svg"
      COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/metadata.xml"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/metadata.xml"
      COMMAND ${CMAKE_COMMAND} -E copy "${LOP_MO_PT_BR}"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt_BR/LC_MESSAGES/${LOP_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E copy "${LOP_MO_PT}"
              "${LOP_PKG_DIR}/${LOP_PKG_NAME}/share/locale/pt/LC_MESSAGES/${LOP_CATALOG}.mo"
      COMMAND ${CMAKE_COMMAND} -E chdir "${LOP_PKG_DIR}"
              ${CMAKE_COMMAND} -E tar "cfz" "${CMAKE_CURRENT_BINARY_DIR}/${LOP_PKG_NAME}.tar.gz"
              --format=gnutar "${LOP_PKG_NAME}"
      WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
      DEPENDS lop_pi
      COMMENT "Gera o tarball do Plugin Manager (${LOP_PKG_NAME}.tar.gz)"
      VERBATIM)
    add_dependencies(package_plugin lop_translations)
  endif()
endif()
