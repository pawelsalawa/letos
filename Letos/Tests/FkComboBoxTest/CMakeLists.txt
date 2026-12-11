find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(tst_fkcomboboxtest
    tst_fkcomboboxtest.cpp
    # These production classes and test mocks are not exported from their DLLs.
    ../../core/impl/dbattacherimpl.cpp
    ../../core/plugins/dbpluginsqlite3.cpp
    ../../core/plugins/dbpluginsqlite3.h
    ../TestUtils/configmock.cpp
    ../TestUtils/extensionmanagermock.cpp
)
letos_set_test_properties(tst_fkcomboboxtest)
target_link_libraries(tst_fkcomboboxtest Qt::Widgets guiLetos)
set_tests_properties(tst_fkcomboboxtest PROPERTIES TIMEOUT 30)
