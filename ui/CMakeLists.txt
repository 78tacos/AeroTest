find_package(Qt6 6.4 REQUIRED COMPONENTS Quick Controls2)

qt_standard_project_setup()

qt_add_executable(aerotest_ui
  main.cpp
)

qt_add_qml_module(aerotest_ui
  URI AeroTestUI
  VERSION 1.0
  QML_FILES
    Main.qml
)

target_link_libraries(aerotest_ui PRIVATE
  aerotest::aerotest
  Qt6::Quick
  Qt6::Controls2
)
aerotest_set_warnings(aerotest_ui)
