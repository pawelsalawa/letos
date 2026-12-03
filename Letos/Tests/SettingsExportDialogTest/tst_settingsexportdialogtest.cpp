#include "dialogs/settingsexportdialog.h"
#include "mocks.h"
#include <QApplication>
#include <QFileDialog>
#include <QTimer>
#include <QtTest>

class SettingsExportDialogTest : public QObject
{
    Q_OBJECT

    private slots:
        void initTestCase()
        {
            initMocks();
        }

        void quickExportUsesSaveDialog()
        {
            bool dialogFound = false;
            QFileDialog::AcceptMode acceptMode = QFileDialog::AcceptOpen;
            QFileDialog::FileMode fileMode = QFileDialog::ExistingFile;

            QTimer timer;
            timer.setInterval(50);
            connect(&timer, &QTimer::timeout, this, [&]()
            {
                QFileDialog* dialog = qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                if (!dialog)
                {
                    for (QWidget* widget : QApplication::topLevelWidgets())
                    {
                        dialog = qobject_cast<QFileDialog*>(widget);
                        if (dialog)
                            break;
                    }
                }

                if (!dialog)
                    return;

                dialogFound = true;
                acceptMode = dialog->acceptMode();
                fileMode = dialog->fileMode();
                timer.stop();
                dialog->reject();
            });
            timer.start();

            QWidget parent;
            SettingsExportDialog::exportToFile(SettingsExportDialog::FUNCTION, &parent);

            QVERIFY2(dialogFound, "Quick export did not present a file dialog.");
            QCOMPARE(acceptMode, QFileDialog::AcceptSave);
            QCOMPARE(fileMode, QFileDialog::AnyFile);
        }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    SettingsExportDialogTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_settingsexportdialogtest.moc"
