cmake_minimum_required(VERSION 3.21)
project(RoomViewer VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Test)
find_program(CARGO_EXECUTABLE cargo REQUIRED)
# Panel style shared by Bonates Qt apps; keep the checkout next to this repository.
set(BONATES_QT_STYLE_DIR "${CMAKE_SOURCE_DIR}/../bonates-qt-style" CACHE PATH "bonates-qt-style checkout")
add_subdirectory(${BONATES_QT_STYLE_DIR} bonates-qt-style)
add_custom_target(room_viewer_bridge ALL
  COMMAND ${CARGO_EXECUTABLE} build --manifest-path ${CMAKE_SOURCE_DIR}/bridge/Cargo.toml
  BYPRODUCTS ${CMAKE_SOURCE_DIR}/bridge/target/debug/room-viewer-bridge
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
qt_add_executable(RoomViewer MACOSX_BUNDLE main.cpp backend.cpp icon/RoomViewer.icns)
set_source_files_properties(icon/RoomViewer.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
add_dependencies(RoomViewer room_viewer_bridge)
add_custom_command(TARGET RoomViewer POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
  ${CMAKE_SOURCE_DIR}/bridge/target/debug/room-viewer-bridge
  $<TARGET_FILE_DIR:RoomViewer>/room-viewer-bridge)
target_link_libraries(RoomViewer PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)
set_target_properties(RoomViewer PROPERTIES
  MACOSX_BUNDLE_GUI_IDENTIFIER com.bonates.roomviewer
  MACOSX_BUNDLE_ICON_FILE RoomViewer.icns)

add_executable(test_open_transaction EXCLUDE_FROM_ALL tests/open_transaction.cpp backend.cpp)
target_include_directories(test_open_transaction PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_open_transaction PRIVATE Qt6::Core Qt6::Gui)

add_executable(test_layer_visibility EXCLUDE_FROM_ALL tests/layer_visibility.cpp backend.cpp)
target_include_directories(test_layer_visibility PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_layer_visibility PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(test_canvas_gestures EXCLUDE_FROM_ALL tests/canvas_gestures.cpp backend.cpp)
target_include_directories(test_canvas_gestures PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_canvas_gestures PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(test_capture EXCLUDE_FROM_ALL tests/capture.cpp backend.cpp)
target_include_directories(test_capture PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_capture PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(test_capture_controls EXCLUDE_FROM_ALL tests/capture_controls.cpp backend.cpp)
target_include_directories(test_capture_controls PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_capture_controls PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(test_recents_mask_drag EXCLUDE_FROM_ALL tests/recents_mask_drag.cpp backend.cpp)
target_include_directories(test_recents_mask_drag PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_recents_mask_drag PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(test_capture_persistence EXCLUDE_FROM_ALL tests/capture_persistence.cpp backend.cpp)
target_include_directories(test_capture_persistence PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_capture_persistence PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Test)

add_executable(test_layer_properties EXCLUDE_FROM_ALL tests/layer_properties.cpp backend.cpp)
target_include_directories(test_layer_properties PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_layer_properties PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(test_panel_style EXCLUDE_FROM_ALL tests/panel_style.cpp backend.cpp)
target_include_directories(test_panel_style PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(test_panel_style PRIVATE PanelStyle Qt6::Core Qt6::Gui Qt6::Widgets)
add_dependencies(test_panel_style bonatesqtstyle)
