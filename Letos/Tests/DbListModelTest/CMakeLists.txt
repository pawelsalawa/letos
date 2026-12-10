find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(tst_dblistmodeltest
    tst_dblistmodeltest.cpp
    # These production classes are not exported from the core DLL.
    ../../core/impl/dbattacherimpl.cpp
    ../../core/plugins/dbpluginsqlite3.cpp
    ../../core/plugins/dbpluginsqlite3.h
    ../TestUtils/configmock.cpp
    ../TestUtils/extensionmanagermock.cpp
)

letos_set_test_properties(tst_dblistmodeltest)
target_link_libraries(tst_dblistmodeltest
    Qt::Widgets
    guiLetos
)
