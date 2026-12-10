find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(tst_editorwindowtest
    tst_editorwindowtest.cpp
    # These production classes and test mocks are not exported from their DLLs.
    ../../core/impl/dbattacherimpl.cpp
    ../../core/plugins/dbpluginsqlite3.cpp
    ../../core/plugins/dbpluginsqlite3.h
    ../TestUtils/configmock.cpp
    ../TestUtils/extensionmanagermock.cpp
)
letos_set_test_properties(tst_editorwindowtest)
target_link_libraries(tst_editorwindowtest Qt::Widgets guiLetos)
set_tests_properties(tst_editorwindowtest PROPERTIES TIMEOUT 30)

if(WIN32)
    string(REPLACE ";" "\\;" editorwindow_test_path "$ENV{PATH}")
    set_tests_properties(tst_editorwindowtest PROPERTIES
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:guiLetos>\;$<TARGET_FILE_DIR:coreLetos>\;$<TARGET_FILE_DIR:TestUtils>\;${editorwindow_test_path}"
    )
endif()
