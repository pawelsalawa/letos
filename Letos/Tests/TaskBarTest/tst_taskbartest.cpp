#include "taskbar.h"
#include <QApplication>
#include <QFile>
#include <QMainWindow>
#include <QMenu>
#include <QToolButton>
#include <QtTest>

class TaskBarTest : public QObject
{
    Q_OBJECT

    private slots:
        void overflowFitsAfterDisablingWrapping()
        {
            QMainWindow window;
            window.setCentralWidget(new QWidget(&window));
            auto* taskBar = new TaskBar(&window);
            taskBar->setObjectName("taskBar");
            taskBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
            window.addToolBar(Qt::BottomToolBarArea, taskBar);

            QFile css(":/css/general.css");
            QVERIFY(css.open(QIODevice::ReadOnly));
            window.setStyleSheet(QString::fromLatin1(css.readAll()));
            window.resize(590, 450);
            taskBar->setWrapping(true);
            for (int i = 0; i < 15; ++i)
                taskBar->addTask(QIcon(), QString("Test Window %1").arg(i));

            window.show();
            QTRY_VERIFY(taskBar->height() > taskBar->minimumSizeHint().height());
            QVERIFY(window.restoreState(window.saveState()));

            const int wrappedHeight = taskBar->height();
            const QSize windowSize = window.size();
            auto* overflow = taskBar->findChild<QToolButton*>("qt_toolbar_ext_button");
            QVERIFY(overflow);
            QVERIFY(!overflow->isVisible());

            QMenu menu(taskBar);
            auto* disableWrapping = menu.addAction("Disable wrapping");
            connect(disableWrapping, &QAction::triggered, taskBar, [taskBar]() { taskBar->setWrapping(false); });
            menu.popup(taskBar->mapToGlobal(QPoint(2, 2)));
            menu.setActiveAction(disableWrapping);
            QTest::keyClick(&menu, Qt::Key_Return);

            QTRY_VERIFY(!taskBar->isWrapping());
            QTRY_VERIFY(taskBar->height() < wrappedHeight);
            QTRY_VERIFY(overflow->isVisible() && taskBar->rect().contains(overflow->geometry().center()));
            QCOMPARE(window.size(), windowSize);
        }
};

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    TaskBarTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_taskbartest.moc"
