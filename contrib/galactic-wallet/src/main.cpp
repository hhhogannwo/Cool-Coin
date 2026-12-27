#include <QVariant>

#include <QMessageBox>
#include <QEvent>
#include <QObject>

class CoolMessageBoxTheme : public QObject
{
protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (event->type() == QEvent::Show) {
            auto *box = qobject_cast<QMessageBox *>(object);
            if (box && !box->property("coolThemeApplied").toBool()) {
                box->setProperty("coolThemeApplied", true);
                box->setStyleSheet(R"QSS(
                    QMessageBox {
                        background-color: #211448;
                        color: #ffffff;
                    }
                    QMessageBox QLabel {
                        color: #ffffff;
                        background: transparent;
                        font-size: 14px;
                    }
                    QMessageBox QTextEdit {
                        background-color: #160d30;
                        color: #ffffff;
                    }
                    QMessageBox QPushButton {
                        background-color: #392568;
                        color: #ffffff;
                        border: 1px solid #9977ff;
                        border-radius: 6px;
                        padding: 10px;
                        min-width: 80px;
                    }
                    QMessageBox QPushButton:hover {
                        background-color: #594090;
                    }
                )QSS");
            }
        }
        return QObject::eventFilter(object, event);
    }
};

#include <QApplication>
#include <QIcon>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/CoolCoin-Icon.png"));
    CoolMessageBoxTheme messageBoxTheme;
    app.installEventFilter(&messageBoxTheme);
    QDir::setCurrent(QCoreApplication::applicationDirPath());

    // CoolWallet Galactic Edition theme
    QFile themeFile("styles/galactic.qss");

    if (themeFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(themeFile.readAll()));
        themeFile.close();
    }

    MainWindow window;
    window.show();

    return app.exec();
}
