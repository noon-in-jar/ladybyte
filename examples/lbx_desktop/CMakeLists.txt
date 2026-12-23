add_executable(ladybyte-lbx-desktop main.cc document.cc)
lbx_add_sources(ladybyte-lbx-desktop PROFILE ladybyte
    editor.lbx editor.lbxh components/menu_bar.lbxh components/toolbar.lbxh
    components/inspector.lbxh components/hierarchy.lbxh)
target_link_libraries(ladybyte-lbx-desktop PRIVATE ladybyte::application ladybyte::ui_declarative)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS styles/editor.css)
file(READ styles/editor.css editor_css)
configure_file(styles/style.h.in style.h @ONLY)
target_include_directories(ladybyte-lbx-desktop PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
if(BUILD_TESTING)
    add_test(NAME lbx.desktop COMMAND ladybyte-lbx-desktop --smoke)
    set_tests_properties(lbx.desktop PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 20)
endif()
