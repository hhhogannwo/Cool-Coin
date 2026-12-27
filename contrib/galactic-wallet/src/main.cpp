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

#ifdef Q_OS_MACOS
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>

static bool prepareMacWallet()
{
    // Test harnesses and explicitly configured external nodes keep their paths.
    if (!qEnvironmentVariable("COOLCOIN_DATADIR").isEmpty()) return true;
    const QString root = QCoreApplication::applicationDirPath();
    const QString cli = QDir(root).filePath("bin/coolcoin-cli");
    const QString daemon = QDir(root).filePath("bin/coolcoind");
    const QString data = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (data.isEmpty() || !QFileInfo(cli).isExecutable() || !QFileInfo(daemon).isExecutable()
        || !QDir().mkpath(data)) return false;
    const QString conf = QDir(data).filePath("coolcoin.conf");
    if (!QFileInfo::exists(conf)) {
        QSaveFile file(conf);
        if (!file.open(QIODevice::WriteOnly)
            || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
            || file.write("server=1\nlisten=1\nrpcport=6463\nport=6464\nfallbackfee=0.00001\n") < 0
            || !file.commit()) return false;
    }
    const QStringList base{QString("-datadir=%1").arg(data), QString("-conf=%1").arg(conf)};
    auto run = [&](const QString& executable, QStringList args, int timeout, QByteArray* output) {
        QProcess process;
        process.start(executable, base + args);
        if (!process.waitForStarted(3000)) return false;
        if (!process.waitForFinished(timeout)) {
            process.kill();
            process.waitForFinished(3000);
            return false;
        }
        if (output) *output = process.readAllStandardOutput();
        return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    };
    QByteArray result;
    if (!run(cli, {"getnetworkinfo"}, 10000, &result)) {
        if (!run(daemon, {"-daemonwait"}, 120000, nullptr)
            || !run(cli, {"getnetworkinfo"}, 15000, &result)) return false;
    }
    if (QJsonDocument::fromJson(result).object().value("version").toInt() != 270303) return false;
    if (!run(cli, {"getblockchaininfo"}, 15000, &result)
        || QJsonDocument::fromJson(result).object().value("chain").toString() != "main") return false;
    if (!run(cli, {"listwallets"}, 10000, &result)) return false;
    const QJsonArray loaded = QJsonDocument::fromJson(result).array();
    if (!loaded.contains(QJsonValue(QStringLiteral("coolwallet")))) {
        if (!run(cli, {"listwalletdir"}, 10000, &result)) return false;
        const QJsonArray wallets = QJsonDocument::fromJson(result).object().value("wallets").toArray();
        bool exists = false;
        for (const QJsonValue& wallet : wallets) {
            if (wallet.toObject().value("name").toString() == "coolwallet") exists = true;
        }
        if (exists) {
            if (!run(cli, {"loadwallet", "coolwallet"}, 120000, nullptr)) return false;
        } else {
            // Do not silently create an empty wallet in place of a different existing wallet.
            if (!wallets.isEmpty() || QFileInfo::exists(QDir(data).filePath("wallets/coolwallet"))
                || QFileInfo::exists(QDir(data).filePath("coolwallet"))) return false;
            if (!run(cli, {"createwallet", "coolwallet"}, 120000, nullptr)) return false;
        }
    }
    qputenv("COOLCOIN_CLI", cli.toUtf8());
    qputenv("COOLCOIN_DATADIR", data.toUtf8());
    qputenv("COOLCOIN_CONF", conf.toUtf8());
    qputenv("COOLCOIN_WALLET", QByteArray("coolwallet"));
    return true;
}
#endif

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

#ifdef Q_OS_MACOS
    if (!prepareMacWallet()) {
        QMessageBox::critical(nullptr, "CoolWallet", "Could not start or connect to the Cool Coin v27.3.3 node and existing wallet. Check the local data folder and RPC port. No wallet was replaced.");
        return 1;
    }
#endif
    MainWindow window;
    window.show();

    return app.exec();
}
