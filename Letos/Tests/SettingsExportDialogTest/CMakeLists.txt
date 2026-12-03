find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(tst_settingsexportdialogtest
    tst_settingsexportdialogtest.cpp
)
letos_set_test_properties(tst_settingsexportdialogtest)
target_link_libraries(tst_settingsexportdialogtest
    Qt::Widgets
    guiLetos
)
