#include <QPlainTextEdit>
#include <QCheckBox>
#include "miningdialog.h"
#include <QMap>
#include <QUrl>
#include <QDesktopServices>
#include <QSpinBox>
#include <QListWidget>
#include <QInputDialog>
#include <QTextBrowser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QPixmap>
#include <QFileDialog>
#include <QSet>
#include <QTimer>
#include <QThread>
#include <QTextCursor>
#include <QProgressBar>
#include <QTextEdit>
#include <QHBoxLayout>
#include <QCoreApplication>
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "qrcodegen.hpp"

#include <QImage>
#include <exception>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QProcess>
#include <QTimer>
#include <QFormLayout>
#include <QDoubleSpinBox>
#include <QVBoxLayout>
#include <QPushButton>
#include <QMessageBox>
#include <QLineEdit>
#include <QDialog>
#include <QClipboard>
#include <QApplication>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QRegularExpression>


namespace {

QString runCoolCoinCli(const QStringList& command, bool useWallet = false)
{
    QProcess process;
    QStringList arguments;

    const QString root =
        QCoreApplication::applicationDirPath();

    const QString cliPath =
        qEnvironmentVariable("COOLCOIN_CLI",
            QDir(root).filePath("bin/coolcoin-cli"));

    const QString dataDir =
        qEnvironmentVariable("COOLCOIN_DATADIR",
            QDir(root).filePath("data"));

    const QString confPath =
        qEnvironmentVariable("COOLCOIN_CONF",
            QDir(dataDir).filePath("coolcoin.conf"));

    arguments << QString("-datadir=%1").arg(dataDir);
    arguments << QString("-conf=%1").arg(confPath);

    if (useWallet) {
        arguments << QString("-rpcwallet=%1").arg(
            qEnvironmentVariable("COOLCOIN_WALLET", "coolwallet"));
    }

    arguments << command;

    process.start(cliPath, arguments);

    if (!process.waitForStarted(3000)) {
        return {};
    }

    if (!process.waitForFinished(15000)) {
        process.kill();
        process.waitForFinished();
        return {};
    }

    if (process.exitStatus() != QProcess::NormalExit ||
        process.exitCode() != 0) {
        return {};
    }

    return QString::fromUtf8(
        process.readAllStandardOutput()
    ).trimmed();
}


bool writeQrCode(const QString& text, const QString& path)
{
    try {
        const qrcodegen::QrCode code = qrcodegen::QrCode::encodeText(
            text.toUtf8().constData(), qrcodegen::QrCode::Ecc::MEDIUM);
        constexpr int border = 4;
        constexpr int scale = 8;
        const int modules = code.getSize() + 2 * border;
        QImage image(modules, modules, QImage::Format_RGB32);
        image.fill(Qt::white);
        for (int y = 0; y < code.getSize(); ++y) {
            for (int x = 0; x < code.getSize(); ++x) {
                if (code.getModule(x, y)) {
                    image.setPixel(x + border, y + border, qRgb(0, 0, 0));
                }
            }
        }
        return image.scaled(modules * scale, modules * scale).save(path, "PNG");
    } catch (const std::exception&) {
        return false;
    }
}

void showRpcConsole(QWidget* parent)
{
    auto* dialog = new QDialog(parent);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("CoolWallet RPC Console");
    dialog->setStyleSheet(R"QSS(
        QDialog {
            background-color: #111827;
            color: #f8fafc;
        }
        QPlainTextEdit, QLineEdit {
            background-color: #080d16;
            color: #ffffff;
            font-family: monospace;
            font-size: 14pt;
            border: 1px solid #64748b;
            border-radius: 6px;
            padding: 10px;
            selection-background-color: #2563eb;
            selection-color: #ffffff;
        }
        QCheckBox {
            color: #ffffff;
            font-size: 11pt;
        }
        QPushButton {
            background-color: #4338ca;
            color: #ffffff;
            font-weight: bold;
            padding: 10px;
            border-radius: 5px;
        }
        QPushButton:hover {
            background-color: #6366f1;
        }
    )QSS");

    dialog->resize(850, 550);

    auto* layout = new QVBoxLayout(dialog);
    auto* output = new QPlainTextEdit(dialog);
    output->setReadOnly(true);
    output->setMaximumBlockCount(3000);

    output->setPlainText(
        "CoolCoin RPC Console\n"
        "Type help to list available commands.\n"
        "Commands may change wallet state or transfer funds.\n"
        "Use single quotes around JSON arguments.\n"
    );

    layout->addWidget(output);

    auto* input = new QLineEdit(dialog);
    input->setPlaceholderText("Enter RPC command, e.g. getblockchaininfo");

    auto* scope = new QCheckBox("Use loaded wallet", dialog);
    scope->setChecked(true);

    auto* hidden = new QCheckBox("Hide command input", dialog);

    auto* run = new QPushButton("Execute", dialog);
    auto* clear = new QPushButton("Clear", dialog);

    auto* controls = new QHBoxLayout;
    controls->addWidget(scope);
    controls->addWidget(hidden);
    controls->addStretch();
    controls->addWidget(run);
    controls->addWidget(clear);

    layout->addWidget(input);
    layout->addLayout(controls);

    QObject::connect(hidden, &QCheckBox::toggled, input,
        [input](bool hide) {
            input->setEchoMode(hide ? QLineEdit::Password : QLineEdit::Normal);
        });

    QObject::connect(clear, &QPushButton::clicked,
                     output, &QPlainTextEdit::clear);

    auto execute = [=]() {
        if (!run->isEnabled()) return;

        QStringList tokens;
        QString token;
        QChar quote;
        bool started = false;
        bool escaped = false;

        for (QChar ch : input->text()) {
            if (escaped) {
                token += ch;
                escaped = false;
                started = true;
            } else if (ch == QChar(92) && quote != QChar(39)) {
                escaped = true;
            } else if (!quote.isNull()) {
                if (ch == quote) quote = QChar();
                else token += ch;
            } else if (ch == QChar(39) || ch == QChar(34)) {
                quote = ch;
                started = true;
            } else if (ch.isSpace()) {
                if (started) tokens << token;
                token.clear();
                started = false;
            } else {
                token += ch;
                started = true;
            }
        }

        if (!quote.isNull() || escaped) {
            output->appendPlainText("Error: incomplete quoted argument.");
            return;
        }

        if (started) tokens << token;
        if (tokens.isEmpty()) return;

        const QString method = tokens.takeFirst().toLower();

        if (!QRegularExpression("^[a-z][a-z0-9_]*$").match(method).hasMatch()) {
            output->appendPlainText("Invalid RPC command.");
            return;
        }

        const QSet<QString> readOnly = {
            "help", "getblockchaininfo", "getnetworkinfo",
            "getmininginfo", "getwalletinfo", "getbalances",
            "getbalance", "getblockcount", "getconnectioncount",
            "getdifficulty", "getnetworkhashps", "listwallets",
            "listunspent", "listtransactions", "gettransaction",
            "getblock", "getblockhash", "getpeerinfo"
        };

        if (!readOnly.contains(method)) {
            if (QMessageBox::question(dialog, "Confirm RPC command",
                "This command may modify the wallet or node, "
                "or transfer funds. Continue?",
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) != QMessageBox::Yes) return;
        }

        QString root = QCoreApplication::applicationDirPath();
        QString data = qEnvironmentVariable(
            "COOLCOIN_DATADIR", QDir(root).filePath("data"));

        QString cli = qEnvironmentVariable(
            "COOLCOIN_CLI", QDir(root).filePath("bin/coolcoin-cli"));

        QStringList args;
        args << "-datadir=" + data
             << "-conf=" + qEnvironmentVariable(
                 "COOLCOIN_CONF", QDir(data).filePath("coolcoin.conf"));

        if (scope->isChecked())
            args << "-rpcwallet=" + qEnvironmentVariable(
                "COOLCOIN_WALLET", "coolwallet");

        args << "-stdin" << method;

        QByteArray payload;
        for (const QString& value : tokens) {
            if (value.contains('\n') || value.contains('\r')) {
                output->appendPlainText("Invalid multiline argument.");
                return;
            }
            payload += value.toUtf8() + '\n';
        }

        output->appendPlainText("> " + method);
        input->clear();
        run->setEnabled(false);

        auto* process = new QProcess(dialog);

        QObject::connect(process, &QProcess::started, dialog,
            [process, payload]() {
                process->write(payload);
                process->closeWriteChannel();
            });

        QObject::connect(process,
            qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            dialog, [=](int code, QProcess::ExitStatus) {
                output->appendPlainText(
                    QString::fromUtf8(process->readAllStandardOutput()));
                output->appendPlainText(
                    QString::fromUtf8(process->readAllStandardError()));
                output->appendPlainText(
                    QString("Exit code: %1").arg(code));
                run->setEnabled(true);
                process->deleteLater();
            });

        QObject::connect(process, &QProcess::errorOccurred, dialog,
            [=](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    output->appendPlainText("Unable to start CoolCoin RPC client.");
                    run->setEnabled(true);
                    process->deleteLater();
                }
            });

        process->start(cli, args);
    };

    QObject::connect(run, &QPushButton::clicked, dialog, execute);
    QObject::connect(input, &QLineEdit::returnPressed, dialog, execute);

    dialog->show();
}


void setLabelText(QWidget* parent,
                  const QString& objectName,
                  const QString& text)
{
    QLabel* label = parent->findChild<QLabel*>(objectName);

    if (label) {
        label->setText(text);
    }
}

QString formatCoinAmount(double amount)
{
    return QString::number(amount, 'f', 8) + " COOL";
}

QString transactionHtml(const QJsonArray& transactions)
{
    if (transactions.isEmpty()) {
        return "<span style='color:#aaaaaa;'>No transactions found.</span>";
    }

    QString html;

    // Display newest transaction first.
    for (int i = transactions.size() - 1; i >= 0; --i) {
        const QJsonObject tx = transactions.at(i).toObject();

        const QString category = tx.value("category").toString();
        const double amount = tx.value("amount").toDouble();
        const qint64 timestamp =
            static_cast<qint64>(tx.value("time").toDouble());
        const int confirmations =
            tx.value("confirmations").toInt();

        QString icon;
        QString description;
        QString amountColor;

        if (category == "generate" ||
            category == "immature" ||
            category == "orphan") {
            icon = "⛏";
            description = "Mined reward";
            amountColor = "#00ff66";
        } else if (category == "send") {
            icon = "↑";
            description = "Sent";
            amountColor = "#ff5555";
        } else {
            icon = "↓";
            description = "Received";
            amountColor = "#00ff66";
        }

        const QString date =
            QDateTime::fromSecsSinceEpoch(timestamp)
                .toString("MM/dd/yyyy hh:mm");

        const QString amountText =
            QString("%1%2 COOL")
                .arg(amount >= 0 ? "+" : "")
                .arg(QString::number(amount, 'f', 8));

        html += QString(
            "<div style='margin-bottom:14px;'>"
            "<span style='font-size:24px;color:#00ff66;'>%1</span>"
            "&nbsp;&nbsp;"
            "<span style='color:white;font-weight:bold;'>%2</span>"
            "<br>"
            "<span style='color:#aaaaaa;'>%3</span>"
            "&nbsp;&nbsp;"
            "<span style='color:%4;font-weight:bold;'>%5</span>"
            "<br>"
            "<span style='color:#777777;'>Confirmations: %6</span>"
            "</div>"
        )
        .arg(icon)
        .arg(description)
        .arg(date)
        .arg(amountColor)
        .arg(amountText)
        .arg(confirmations);
    }

    return html;
}

} // namespace

#ifndef Q_OS_MACOS
static void ensureFallbackFee()
{
    const QString dataDir = "data";
    const QString configPath = dataDir + "/coolcoin.conf";
    const QString fallbackLine = "fallbackfee=0.00001000";

    QDir().mkpath(dataDir);

    QFile file(configPath);

    QString contents;

    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return;
        }

        QTextStream input(&file);
        contents = input.readAll();
        file.close();

        if (contents.contains(QRegularExpression(
                R"((^|\n)\s*fallbackfee\s*=)",
                QRegularExpression::MultilineOption))) {
            return;
        }
    }

    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return;
    }

    QTextStream output(&file);

    if (!contents.isEmpty() && !contents.endsWith('\n')) {
        output << '\n';
    }

    output << fallbackLine << '\n';
    file.close();
}
#endif

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow)
{
#ifndef Q_OS_MACOS
    // On macOS startup writes the real configuration. The relative "data"
    // folder would be inside the signed application bundle.
    ensureFallbackFee();
#endif

    ui->setupUi(this);

    if (auto* consoleButton = findChild<QPushButton*>("consoleButton")) {
        connect(consoleButton, &QPushButton::clicked, this,
                [this]() { showRpcConsole(this); });
    }


    // COOLWALLET_LIVE_LOCAL_HASHRATE_BEGIN
    //
    // Read live mining speed from CKPool first.
    // Fall back to adding the newest rate from every minerd thread.

    auto *coolLocalHashrateTimer = new QTimer(this);
    coolLocalHashrateTimer->setInterval(1000);

    connect(
        coolLocalHashrateTimer,
        &QTimer::timeout,
        this,
        [this]()
        {
            const QString appDir =
                QCoreApplication::applicationDirPath();

            const QString parentDir =
                QFileInfo(appDir).absoluteDir().absolutePath();

            const QString grandParentDir =
                QFileInfo(parentDir).absoluteDir().absolutePath();

            QStringList searchRoots = {
                appDir,
                appDir + "/logs",
                appDir + "/mining-runtime",
                parentDir,
                parentDir + "/logs",
                parentDir + "/mining-runtime",
                grandParentDir + "/logs",
                grandParentDir + "/mining-runtime"
            };

            QString newestCkpoolLog;
            QString newestMinerdLog;

            qint64 newestCkpoolModified = 0;
            qint64 newestMinerdModified = 0;

            for (const QString &root : searchRoots)
            {
                if (!QFileInfo::exists(root))
                    continue;

                QDirIterator iterator(
                    root,
                    QStringList() << "*.log",
                    QDir::Files,
                    QDirIterator::Subdirectories
                );

                while (iterator.hasNext())
                {
                    const QString path = iterator.next();
                    const QFileInfo info(path);
                    const QString name =
                        info.fileName().toLower();

                    const qint64 modified =
                        info.lastModified().toMSecsSinceEpoch();

                    if (
                        name.contains("ckpool") &&
                        modified > newestCkpoolModified
                    )
                    {
                        newestCkpoolModified = modified;
                        newestCkpoolLog = path;
                    }

                    if (
                        name.contains("minerd") &&
                        modified > newestMinerdModified
                    )
                    {
                        newestMinerdModified = modified;
                        newestMinerdLog = path;
                    }
                }
            }

            auto readTail =
                [](const QString &path, qint64 bytes) -> QString
            {
                if (path.isEmpty())
                    return {};

                QFile file(path);

                if (!file.open(QIODevice::ReadOnly))
                    return {};

                if (file.size() > bytes)
                    file.seek(file.size() - bytes);

                return QString::fromUtf8(file.readAll());
            };

            double totalHashesPerSecond = 0.0;
            QString displayText = "0 H/s";

            /*
             * CKPool example:
             *
             * 67.5MH/s  0.0 SPS  1 users  1 workers  5 shares
             */
            const QString ckpoolText =
                readTail(newestCkpoolLog, 1024 * 1024);

            QRegularExpression ckpoolRegex(
                R"(([0-9]+(?:\.[0-9]+)?)\s*([kKmMgGtT]?H/s)\s+[0-9.]+\s+SPS\s+\d+\s+users?\s+\d+\s+workers?)"
            );

            auto ckpoolMatches =
                ckpoolRegex.globalMatch(ckpoolText);

            double latestPoolValue = 0.0;
            QString latestPoolUnit;

            while (ckpoolMatches.hasNext())
            {
                const QRegularExpressionMatch match =
                    ckpoolMatches.next();

                latestPoolValue =
                    match.captured(1).toDouble();

                latestPoolUnit =
                    match.captured(2).toUpper();
            }

            if (latestPoolValue > 0.0)
            {
                double multiplier = 1.0;

                if (latestPoolUnit == "KH/S")
                    multiplier = 1000.0;
                else if (latestPoolUnit == "MH/S")
                    multiplier = 1000000.0;
                else if (latestPoolUnit == "GH/S")
                    multiplier = 1000000000.0;
                else if (latestPoolUnit == "TH/S")
                    multiplier = 1000000000000.0;

                totalHashesPerSecond =
                    latestPoolValue * multiplier;

                displayText =
                    QString::number(latestPoolValue, 'f', 2)
                    + " "
                    + latestPoolUnit;
            }

            /*
             * minerd fallback:
             *
             * thread 20: 134217696 hashes, 2662 khash/s
             */
            if (totalHashesPerSecond <= 0.0)
            {
                const QString minerdText =
                    readTail(newestMinerdLog, 2 * 1024 * 1024);

                QRegularExpression minerdRegex(
                    R"(thread\s+(\d+):\s+\d+\s+hashes,\s+([0-9]+(?:\.[0-9]+)?)\s+khash/s)",
                    QRegularExpression::CaseInsensitiveOption
                );

                QMap<int, double> threadRates;

                auto minerdMatches =
                    minerdRegex.globalMatch(minerdText);

                while (minerdMatches.hasNext())
                {
                    const QRegularExpressionMatch match =
                        minerdMatches.next();

                    const int threadNumber =
                        match.captured(1).toInt();

                    const double khash =
                        match.captured(2).toDouble();

                    threadRates[threadNumber] = khash;
                }

                double totalKhash = 0.0;

                for (
                    auto it = threadRates.constBegin();
                    it != threadRates.constEnd();
                    ++it
                )
                {
                    totalKhash += it.value();
                }

                if (totalKhash > 0.0)
                {
                    totalHashesPerSecond =
                        totalKhash * 1000.0;

                    if (totalKhash >= 1000000.0)
                    {
                        displayText =
                            QString::number(
                                totalKhash / 1000000.0,
                                'f',
                                3
                            )
                            + " GH/s";
                    }
                    else if (totalKhash >= 1000.0)
                    {
                        displayText =
                            QString::number(
                                totalKhash / 1000.0,
                                'f',
                                3
                            )
                            + " MH/s";
                    }
                    else
                    {
                        displayText =
                            QString::number(
                                totalKhash,
                                'f',
                                3
                            )
                            + " KH/s";
                    }
                }
            }

            ui->localHashrateValue->setText(displayText);
        }
    );

    // Replaced by live mining dialog statistics.


    // COOLWALLET_LIVE_LOCAL_HASHRATE_END


    // LIVE_DASHBOARD_PATCH_BEGIN
    //
    // Updates the Mining Status and Connected Peers cards directly from:
    //   1. CKPool/minerd logs
    //   2. Established TCP connections on Cool Coin P2P port 6464
    //
    // This intentionally does not depend on RPC authentication.

    auto *liveDashboardTimer = new QTimer(this);
    liveDashboardTimer->setInterval(1000);

    connect(liveDashboardTimer, &QTimer::timeout, this, [this]() {
        const QString appDir = QCoreApplication::applicationDirPath();
        const QString parentDir =
            QFileInfo(appDir).absoluteDir().absolutePath();

        /*
         * Locate current mining logs.
         *
         * Running from the source build normally uses:
         *   build/mining-runtime/...
         *
         * Running from the portable release normally uses:
         *   logs/...
         */
        QStringList searchRoots = {
            appDir + "/logs",
            appDir + "/mining-runtime",
            parentDir + "/logs",
            parentDir + "/mining-runtime"
        };

        QString newestCkpoolLog;
        QString newestMinerdLog;
        qint64 newestCkpoolTime = 0;
        qint64 newestMinerdTime = 0;

        for (const QString &root : searchRoots) {
            QDir rootDir(root);
            if (!rootDir.exists()) {
                continue;
            }

            QDirIterator it(
                root,
                QStringList() << "*.log",
                QDir::Files,
                QDirIterator::Subdirectories
            );

            while (it.hasNext()) {
                const QString path = it.next();
                const QFileInfo info(path);
                const QString lowerName = info.fileName().toLower();
                const qint64 modified =
                    info.lastModified().toMSecsSinceEpoch();

                if (lowerName.contains("ckpool") &&
                    modified > newestCkpoolTime) {
                    newestCkpoolTime = modified;
                    newestCkpoolLog = path;
                }

                if (lowerName.contains("minerd") &&
                    modified > newestMinerdTime) {
                    newestMinerdTime = modified;
                    newestMinerdLog = path;
                }
            }
        }

        auto readLogTail = [](const QString &path,
                              qint64 maximumBytes) -> QString {
            if (path.isEmpty()) {
                return {};
            }

            QFile file(path);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                return {};
            }

            const qint64 size = file.size();
            if (size > maximumBytes) {
                file.seek(size - maximumBytes);
            }

            return QString::fromUtf8(file.readAll());
        };


        auto* mining = dynamic_cast<MiningDialog*>(
            findChild<QDialog*>("coolcoinMiningDialog",
                                Qt::FindDirectChildrenOnly));

        const bool soloActive = mining && mining->soloMiningActive();
        const bool poolActive = mining && mining->poolMiningActive();

        const double solo = mining ? mining->soloHashrateHps() : 0.0;
        const double pool = mining ? mining->poolHashrateHps() : 0.0;
        const double localHashrateHps = solo + pool;

        auto formatRate = [](double rate) -> QString {
            if (rate >= 1e12) return QString::number(rate/1e12,'f',3)+" TH/s";
            if (rate >= 1e9) return QString::number(rate/1e9,'f',3)+" GH/s";
            if (rate >= 1e6) return QString::number(rate/1e6,'f',3)+" MH/s";
            if (rate >= 1e3) return QString::number(rate/1e3,'f',3)+" KH/s";
            return QString::number(rate,'f',0)+" H/s";
        };

        ui->localHashrateValue->setText(formatRate(localHashrateHps));
        ui->localHashrateValue->setToolTip(
            "Solo: " + formatRate(solo) + "\\nPool: " + formatRate(pool));


        /*
         * Show a genuinely active status only while a hashrate is present.
         */
        if (soloActive || poolActive) {
            ui->miningStateValue->setText(QString::fromUtf8("⚒ MINING"));
            ui->miningStateValue->setStyleSheet(
                "color:#00ff88; font-weight:700;"
            );
        } else {
            ui->miningStateValue->setText(QString::fromUtf8("⚒ READY"));
            ui->miningStateValue->setStyleSheet(
                "color:#00ff88; font-weight:700;"
            );
        }

#ifdef Q_OS_LINUX
        /*
         * Read established Cool Coin P2P connections directly from Linux.
         * This keeps the peer card working even when rpcuser/rpcpassword
         * do not match.
         */
        QProcess ssProcess;
        ssProcess.start(
            "ss",
            QStringList() << "-Htn" << "state" << "established"
        );

        QStringList peerAddresses;

        if (ssProcess.waitForFinished(1500)) {
            const QString output =
                QString::fromUtf8(ssProcess.readAllStandardOutput());

            const QStringList lines =
                output.split('\n', Qt::SkipEmptyParts);

            QSet<QString> uniquePeers;

            for (const QString &line : lines) {
                const QString simplified = line.simplified();

                if (!simplified.contains(":6464")) {
                    continue;
                }

                const QStringList fields =
                    simplified.split(' ', Qt::SkipEmptyParts);

                if (fields.size() < 4) {
                    continue;
                }

                QString localAddress;
                QString remoteAddress;

                /*
                 * ss output is normally:
                 * Recv-Q Send-Q LocalAddress PeerAddress
                 */
                if (fields.size() >= 4) {
                    localAddress = fields.at(fields.size() - 2);
                    remoteAddress = fields.at(fields.size() - 1);
                }

                QString peer = remoteAddress;

                /*
                 * If the remote side is the local Cool Coin port, the
                 * connection is inbound; display the opposite endpoint.
                 */
                if (remoteAddress.endsWith(":6464") &&
                    !localAddress.endsWith(":6464")) {
                    peer = localAddress;
                }

                peer.remove('[');
                peer.remove(']');

                if (peer.isEmpty() ||
                    peer.startsWith("127.0.0.1:") ||
                    peer.startsWith("0.0.0.0:") ||
                    peer.startsWith("::1:")) {
                    continue;
                }

                uniquePeers.insert(peer);
            }

            peerAddresses = uniquePeers.values();
            peerAddresses.sort();
        }

        if (peerAddresses.isEmpty()) {
            ui->connectedPeersValue->setText("No peers");
        } else {
            QStringList displayedPeers;

            const int maximumDisplayedPeers = 6;

            for (int index = 0;
                 index < peerAddresses.size() &&
                 index < maximumDisplayedPeers;
                 ++index) {
                displayedPeers
                    << QString::fromUtf8("● ") + peerAddresses.at(index);
            }

            if (peerAddresses.size() > maximumDisplayedPeers) {
                displayedPeers
                    << QString("+%1 more")
                           .arg(peerAddresses.size() -
                                maximumDisplayedPeers);
            }

            ui->connectedPeersValue->setText(
                displayedPeers.join('\n')
            );
        }
#endif
    });

    liveDashboardTimer->start();


    // LIVE_DASHBOARD_PATCH_END

    setWindowTitle("Cool Wallet");

    QPushButton* sendButton =
        findChild<QPushButton*>("sendButton");

    if (sendButton) {
        connect(
            sendButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);
                dialog.setWindowTitle("Send COOL");

                dialog.setObjectName("sendCoolDialog");
                dialog.setStyleSheet(R"QSS(
                    QDialog#sendCoolDialog {
                        background-color: #24134D;
                        color: #FFFFFF;
                    }
                    QDialog#sendCoolDialog QLabel {
                        color: #FFFFFF;
                        background: transparent;
                    }
                    QDialog#sendCoolDialog QLineEdit,
                    QDialog#sendCoolDialog QDoubleSpinBox {
                        background-color: #1B1043;
                        color: #FFFFFF;
                        border: 2px solid #A78BFA;
                        border-radius: 6px;
                        padding: 6px;
                    }
                    QDialog#sendCoolDialog QPushButton {
                        background-color: #555565;
                        color: #FFFFFF;
                        border: 2px solid #A78BFA;
                        border-radius: 8px;
                        min-height: 30px;
                        padding: 5px 12px;
                        font-weight: bold;
                    }
                    QDialog#sendCoolDialog QPushButton:hover {
                        background-color: #777789;
                    }
                    QDialog#sendCoolDialog QPushButton:pressed {
                        background-color: #8B5CF6;
                    }
                )QSS");

                dialog.setMinimumWidth(540);

                QVBoxLayout* mainLayout =
                    new QVBoxLayout(&dialog);

                QLabel* title =
                    new QLabel("Send COOL", &dialog);

                title->setStyleSheet(
                    "color:#C4B5FD;"
                    "font-size:22pt;"
                    "font-weight:bold;"
                    "margin-bottom:12px;"
                );

                QFormLayout* formLayout =
                    new QFormLayout();

                QLineEdit* addressEdit =
                    new QLineEdit(&dialog);

                addressEdit->setPlaceholderText(
                    "Enter CoolCoin address"
                );

                QDoubleSpinBox* amountEdit =
                    new QDoubleSpinBox(&dialog);

                amountEdit->setDecimals(8);
                amountEdit->setMinimum(0.00000001);
                amountEdit->setMaximum(2100000000.0);
                amountEdit->setSingleStep(1.0);
                amountEdit->setSuffix(" COOL");

                QLineEdit* memoEdit =
                    new QLineEdit(&dialog);

                memoEdit->setPlaceholderText(
                    "Optional memo"
                );

                formLayout->addRow(
                    "Recipient address:",
                    addressEdit
                );

                formLayout->addRow(
                    "Amount:",
                    amountEdit
                );

                formLayout->addRow(
                    "Memo:",
                    memoEdit
                );

                QLabel* status =
                    new QLabel(&dialog);

                status->setWordWrap(true);

                QPushButton* confirmButton =
                    new QPushButton(
                        "Send COOL",
                        &dialog
                    );

                QPushButton* cancelButton =
                    new QPushButton(
                        "Cancel",
                        &dialog
                    );

                mainLayout->addWidget(title);
                mainLayout->addLayout(formLayout);
                mainLayout->addWidget(status);
                mainLayout->addWidget(confirmButton);
                mainLayout->addWidget(cancelButton);

                connect(
                    cancelButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::reject
                );

                connect(
                    confirmButton,
                    &QPushButton::clicked,
                    &dialog,
                    [this,
                     &dialog,
                     addressEdit,
                     amountEdit,
                     memoEdit,
                     status,
                     confirmButton]() {
                        const QString address =
                            addressEdit->text().trimmed();

                        const double amount =
                            amountEdit->value();

                        if (address.isEmpty()) {
                            status->setText(
                                "Enter a recipient address."
                            );

                            status->setStyleSheet(
                                "color:#ff5555;"
                                "font-weight:bold;"
                            );

                            return;
                        }

                        const QString validationJson =
                            runCoolCoinCli(
                                {
                                    "validateaddress",
                                    address
                                }
                            );

                        if (validationJson.isEmpty()) {
                            status->setText(
                                "Node offline."
                            );

                            status->setStyleSheet(
                                "color:#ff5555;"
                                "font-weight:bold;"
                            );

                            return;
                        }

                        const QJsonObject validation =
                            QJsonDocument::fromJson(
                                validationJson.toUtf8()
                            ).object();

                        if (!validation.value("isvalid").toBool()) {
                            status->setText(
                                "Invalid CoolCoin address."
                            );

                            status->setStyleSheet(
                                "color:#ff5555;"
                                "font-weight:bold;"
                            );

                            return;
                        }

                        const QString amountText =
                            QString::number(
                                amount,
                                'f',
                                8
                            );

                        const QString confirmation =
                            QString(
                                "Send %1 COOL to:\n\n%2\n\n"
                                "This transaction cannot be reversed."
                            )
                            .arg(amountText)
                            .arg(address);

                        QMessageBox confirmBox(this);
                        confirmBox.setWindowTitle("Confirm COOL Transaction");
                        confirmBox.setIcon(QMessageBox::Question);
                        confirmBox.setTextFormat(Qt::PlainText);
                        confirmBox.setText(confirmation);
                        confirmBox.setStandardButtons(
                            QMessageBox::Yes | QMessageBox::No);
                        confirmBox.setDefaultButton(QMessageBox::No);
                        confirmBox.setEscapeButton(QMessageBox::No);

                        confirmBox.setStyleSheet(
                            "QMessageBox { background-color: #211448; }"
                            "QLabel { color: #ffffff; background: transparent; font-size: 14px; }"
                            "QPushButton { background-color: #392568; color: white; "
                            "border: 1px solid #9977ff; border-radius: 6px; "
                            "padding: 10px; min-width: 80px; }"
                            "QPushButton:hover { background-color: #594090; }"
                        );

                        const auto answer =
                            static_cast<QMessageBox::StandardButton>(
                                confirmBox.exec());

                        if (answer != QMessageBox::Yes) {
                            return;
                        }

                        confirmButton->setEnabled(false);
                        status->setText("Sending transaction...");
                        status->setStyleSheet(
                            "color:#ffaa00;"
                            "font-weight:bold;"
                        );

                        QStringList command{
                            "sendtoaddress",
                            address,
                            amountText
                        };

                        if (!memoEdit->text().trimmed().isEmpty()) {
                            command
                                << memoEdit->text().trimmed()
                                << memoEdit->text().trimmed();
                        }

                        const QString transactionId =
                            runCoolCoinCli(
                                command,
                                true
                            );

                        confirmButton->setEnabled(true);

                        if (transactionId.isEmpty()) {
                            status->setText(
                                "Transaction failed. Check the "
                                "wallet balance, wallet lock status, "
                                "address, and node connection."
                            );

                            status->setStyleSheet(
                                "color:#ff5555;"
                                "font-weight:bold;"
                            );

                            return;
                        }

                        QMessageBox::information(
                            this,
                            "COOL Sent",
                            QString(
                                "Transaction sent successfully.\n\n"
                                "Transaction ID:\n%1"
                            ).arg(transactionId)
                        );

                        dialog.accept();
                    }
                );

                dialog.exec();
            }
        );
    }

    QPushButton* receiveButton =
        findChild<QPushButton*>("receiveButton");

    if (receiveButton) {
        connect(
            receiveButton,
            &QPushButton::clicked,
            this,
            [this]() {
                const QString address =
                    runCoolCoinCli({"getnewaddress"}, true);

                if (address.isEmpty()) {
                    QMessageBox warningBox(
                        QMessageBox::Warning,
                        "Receive COOL",
                        "Wallet offline or not loaded.",
                        QMessageBox::Ok,
                        this
                    );
                    warningBox.setStyleSheet(R"QSS(
                        QMessageBox {
                            background-color: #24134D;
                            color: #FFFFFF;
                        }
                        QMessageBox QLabel {
                            color: #FFFFFF;
                            background: transparent;
                            font-size: 13px;
                        }
                        QMessageBox QPushButton {
                            background-color: #555565;
                            color: #FFFFFF;
                            border: 2px solid #A78BFA;
                            border-radius: 8px;
                            min-width: 80px;
                            min-height: 30px;
                            padding: 5px 12px;
                            font-weight: bold;
                        }
                        QMessageBox QPushButton:hover {
                            background-color: #777789;
                        }
                    )QSS");
                    warningBox.exec();
                    return;
                }

                QDialog dialog(this);
                dialog.setWindowTitle("Receive COOL");
                dialog.setMinimumWidth(520);

                QVBoxLayout* layout =
                    new QVBoxLayout(&dialog);

                QLabel* title =
                    new QLabel("Receive COOL", &dialog);

                title->setStyleSheet(
                    "color:#00ff66;"
                    "font-size:22pt;"
                    "font-weight:bold;"
                );

                QLabel* qrLabel =
                    new QLabel(&dialog);

                qrLabel->setAlignment(Qt::AlignCenter);
                qrLabel->setMinimumSize(300, 300);
                qrLabel->setStyleSheet(
                    "QLabel {"
                    "background:#ffffff;"
                    "border:8px solid #ffffff;"
                    "border-radius:8px;"
                    "}"
                );

                QLineEdit* addressEdit =
                    new QLineEdit(address, &dialog);

                addressEdit->setReadOnly(true);
                addressEdit->setAlignment(Qt::AlignCenter);
                addressEdit->setMinimumHeight(38);

                QPushButton* copyButton =
                    new QPushButton("Copy Address", &dialog);

                QPushButton* newAddressButton =
                    new QPushButton("Generate New Address", &dialog);

                QPushButton* saveQrButton =
                    new QPushButton("Save QR Code", &dialog);

                QPushButton* closeButton =
                    new QPushButton("Close", &dialog);

                QLabel* status =
                    new QLabel("Address ready.", &dialog);

                status->setAlignment(Qt::AlignCenter);

                const QString qrFile =
                    QDir::tempPath() +
                    "/coolwallet-receive-qr.png";

                auto updateQrCode =
                    [qrLabel, addressEdit, status, qrFile]() {
                        QFile::remove(qrFile);

                        if (!writeQrCode(addressEdit->text(), qrFile)) {
                            qrLabel->clear();
                            qrLabel->setText(
                                "Could not generate QR code."
                            );
                            status->setText(
                                "QR-code generation failed."
                            );
                            return;
                        }

                        QPixmap qrPixmap(qrFile);

                        if (qrPixmap.isNull()) {
                            qrLabel->clear();
                            qrLabel->setText(
                                "Could not load QR code."
                            );
                            status->setText(
                                "QR image could not be loaded."
                            );
                            return;
                        }

                        qrLabel->setPixmap(
                            qrPixmap.scaled(
                                300,
                                300,
                                Qt::KeepAspectRatio,
                                Qt::FastTransformation
                            )
                        );

                        status->setText(
                            "Address and QR code ready."
                        );
                    };

                layout->addWidget(title);
                layout->addWidget(qrLabel);
                layout->addWidget(addressEdit);
                layout->addWidget(copyButton);
                layout->addWidget(newAddressButton);
                layout->addWidget(saveQrButton);
                layout->addWidget(status);
                layout->addWidget(closeButton);

                updateQrCode();

                connect(
                    copyButton,
                    &QPushButton::clicked,
                    &dialog,
                    [addressEdit, status]() {
                        QApplication::clipboard()->setText(
                            addressEdit->text()
                        );
                        status->setText("Address copied.");
                    }
                );

                connect(
                    newAddressButton,
                    &QPushButton::clicked,
                    &dialog,
                    [addressEdit, status, updateQrCode]() {
                        const QString newAddress =
                            runCoolCoinCli({"getnewaddress"}, true);

                        if (newAddress.isEmpty()) {
                            status->setText(
                                "Could not generate address."
                            );
                        } else {
                            addressEdit->setText(newAddress);
                            updateQrCode();
                        }
                    }
                );

                connect(
                    saveQrButton,
                    &QPushButton::clicked,
                    &dialog,
                    [addressEdit, status, qrFile, updateQrCode, &dialog]() {
                        updateQrCode();

                        if (!QFile::exists(qrFile)) {
                            status->setText(
                                "No QR code is available to save."
                            );
                            return;
                        }

                        const QString defaultName =
                            QDir::homePath() +
                            "/CoolCoin-" +
                            addressEdit->text().left(12) +
                            "-QR.png";

                        const QString destination =
                            QFileDialog::getSaveFileName(
                                &dialog,
                                "Save Cool Coin QR Code",
                                defaultName,
                                "PNG Images (*.png)"
                            );

                        if (destination.isEmpty()) {
                            return;
                        }

                        QFile::remove(destination);

                        if (QFile::copy(qrFile, destination)) {
                            status->setText(
                                "QR code saved successfully."
                            );
                        } else {
                            status->setText(
                                "Could not save QR code."
                            );
                        }
                    }
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                dialog.exec();
            }
        );
    }


    QPushButton* overviewButton =
        findChild<QPushButton*>("overviewButton");

    if (overviewButton) {
        connect(
            overviewButton,
            &QPushButton::clicked,
            this,
            [this]() {
                // The Galactic dashboard is the main window.
                // Return focus without displaying an unnecessary popup.
                // Overview is already displayed.
                // No window activation is needed on Wayland.
            }
        );
    }

    QPushButton* sendNavButton =
        findChild<QPushButton*>("sendNavButton");

    if (sendNavButton && sendButton) {
        connect(
            sendNavButton,
            &QPushButton::clicked,
            sendButton,
            &QPushButton::click
        );
    }

    QPushButton* receiveNavButton =
        findChild<QPushButton*>("receiveNavButton");

    if (receiveNavButton && receiveButton) {
        connect(
            receiveNavButton,
            &QPushButton::clicked,
            receiveButton,
            &QPushButton::click
        );
    }

    QPushButton* miningButton =
        findChild<QPushButton*>("miningButton");

    if (miningButton) {
        connect(
            miningButton,
            &QPushButton::clicked,
            this,
            [this, dialog = static_cast<MiningDialog*>(nullptr)]() mutable {
                if (!dialog) {
                    dialog = new MiningDialog(this);
                    dialog->setObjectName("coolcoinMiningDialog");
                    dialog->setAttribute(Qt::WA_DeleteOnClose, false);
                    dialog->setModal(false);
                }
                dialog->show();
                dialog->raise();
                dialog->activateWindow();
            }
        );
    }

    QPushButton* transactionHistoryButton =
        findChild<QPushButton*>("transactionHistoryButton");

    if (transactionHistoryButton) {
        connect(
            transactionHistoryButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);

                dialog.setWindowTitle(
                    "CoolWallet Transaction History"
                );

                dialog.setModal(true);
                dialog.resize(760, 620);

                dialog.setStyleSheet(
                    "QDialog {"
                    "  background-color:#24134D;"
                    "  color:#f0f7ff;"
                    "}"
                    "QLabel {"
                    "  color:#f0f7ff;"
                    "}"
                    "QTextBrowser {"
                    "  background-color:#1B1043;"
                    "  color:#f0f7ff;"
                    "  border:2px solid #A78BFA;"
                    "  border-radius:10px;"
                    "  padding:12px;"
                    "  selection-background-color:#A78BFA;"
                    "  selection-color:#24134D;"
                    "}"
                    "QPushButton {"
                    "  min-width:120px;"
                    "  min-height:36px;"
                    "  padding:5px 16px;"
                    "  color:#f0f7ff;"
                    "  background-color:#555565;"
                    "  border:2px solid #A78BFA;"
                    "  border-radius:8px;"
                    "  font-weight:700;"
                    "}"
                    "QPushButton:hover {"
                    "  background-color:#777789;"
                    "}"
                    "QPushButton:pressed {"
                    "  background-color:#A78BFA;"
                    "  color:#24134D;"
                    "}"
                );

                QVBoxLayout* mainLayout =
                    new QVBoxLayout(&dialog);

                mainLayout->setContentsMargins(
                    18,
                    18,
                    18,
                    18
                );

                mainLayout->setSpacing(12);

                QLabel* titleLabel =
                    new QLabel(
                        "☷  TRANSACTION HISTORY",
                        &dialog
                    );

                titleLabel->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:18px;"
                    "font-weight:800;"
                    "padding:4px;"
                );

                QLabel* subtitleLabel =
                    new QLabel(
                        "Recent Cool Coin wallet activity",
                        &dialog
                    );

                subtitleLabel->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                    "padding-bottom:4px;"
                );

                QTextBrowser* historyBrowser =
                    new QTextBrowser(&dialog);

                historyBrowser->setOpenExternalLinks(false);
                historyBrowser->setReadOnly(true);

                historyBrowser->setTextInteractionFlags(
                    Qt::TextSelectableByMouse |
                    Qt::LinksAccessibleByMouse
                );

                QPushButton* refreshButton =
                    new QPushButton(
                        "↻  Refresh",
                        &dialog
                    );

                QPushButton* closeButton =
                    new QPushButton(
                        "Close",
                        &dialog
                    );

                QHBoxLayout* buttonLayout =
                    new QHBoxLayout();

                buttonLayout->addWidget(refreshButton);
                buttonLayout->addStretch();
                buttonLayout->addWidget(closeButton);

                mainLayout->addWidget(titleLabel);
                mainLayout->addWidget(subtitleLabel);
                mainLayout->addWidget(historyBrowser, 1);
                mainLayout->addLayout(buttonLayout);

                const auto loadTransactionHistory =
                    [this, historyBrowser]() {
                        historyBrowser->setHtml(
                            "<div style='"
                            "color:#A78BFA;"
                            "font-size:14px;"
                            "padding:20px;"
                            "text-align:center;"
                            "'>"
                            "Loading Cool Coin transactions..."
                            "</div>"
                        );

                        QApplication::processEvents();

                        const QString transactionsJson =
                            runCoolCoinCli(
                                {
                                    "listtransactions",
                                    "*",
                                    "100",
                                    "0",
                                    "true"
                                },
                                true
                            ).trimmed();

                        if (transactionsJson.isEmpty()) {
                            historyBrowser->setHtml(
                                "<div style='"
                                "color:#ff7777;"
                                "font-size:14px;"
                                "padding:24px;"
                                "text-align:center;"
                                "'>"
                                "<b>Transaction history unavailable</b>"
                                "<br><br>"
                                "The wallet may be offline, locked, "
                                "or not loaded."
                                "</div>"
                            );

                            return;
                        }

                        QJsonParseError parseError;

                        const QJsonDocument transactionDocument =
                            QJsonDocument::fromJson(
                                transactionsJson.toUtf8(),
                                &parseError
                            );

                        if (
                            parseError.error !=
                                QJsonParseError::NoError ||
                            !transactionDocument.isArray()
                        ) {
                            historyBrowser->setHtml(
                                QString(
                                    "<div style='"
                                    "color:#ff7777;"
                                    "font-size:14px;"
                                    "padding:24px;"
                                    "'>"
                                    "<b>Could not read transaction data.</b>"
                                    "<br><br>"
                                    "%1"
                                    "</div>"
                                ).arg(
                                    transactionsJson
                                        .left(600)
                                        .toHtmlEscaped()
                                )
                            );

                            return;
                        }

                        const QJsonArray transactions =
                            transactionDocument.array();

                        QString historyHtml =
                            "<html>"
                            "<body style='"
                            "background-color:#1B1043;"
                            "color:#f0f7ff;"
                            "font-family:sans-serif;"
                            "margin:4px;"
                            "'>";

                        historyHtml +=
                            QString(
                                "<div style='"
                                "color:#a8bdd0;"
                                "font-size:12px;"
                                "margin-bottom:16px;"
                                "'>"
                                "Showing %1 recent transaction%2"
                                "</div>"
                            )
                                .arg(transactions.size())
                                .arg(
                                    transactions.size() == 1
                                        ? ""
                                        : "s"
                                );

                        historyHtml +=
                            transactionHtml(transactions);

                        historyHtml +=
                            "</body>"
                            "</html>";

                        historyBrowser->setHtml(historyHtml);
                    };

                connect(
                    refreshButton,
                    &QPushButton::clicked,
                    &dialog,
                    loadTransactionHistory
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                loadTransactionHistory();

                dialog.exec();
            }
        );
    }

    QPushButton* addressBookButton =
        findChild<QPushButton*>("addressBookButton");

    if (addressBookButton) {
        disconnect(
            addressBookButton,
            nullptr,
            this,
            nullptr
        );

        connect(
            addressBookButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);

                dialog.setWindowTitle(
                    "CoolWallet Address Book"
                );

                dialog.resize(820, 560);
                dialog.setModal(true);

                dialog.setStyleSheet(
                    "QDialog {"
                    " background:#24134D;"
                    " color:white;"
                    "}"
                    "QLabel {"
                    " color:white;"
                    "}"
                    "QListWidget {"
                    " background:#1B1043;"
                    " color:white;"
                    " border:2px solid #A78BFA;"
                    " border-radius:8px;"
                    " padding:8px;"
                    " font-size:13px;"
                    "}"
                    "QListWidget::item {"
                    " padding:10px;"
                    " border-bottom:1px solid #61409C;"
                    "}"
                    "QListWidget::item:selected {"
                    " background:#5634A0;"
                    " color:white;"
                    "}"
                    "QPushButton {"
                    " min-height:36px;"
                    " padding:5px 14px;"
                    " background:#555565;"
                    " color:white;"
                    " border:2px solid #A78BFA;"
                    " border-radius:8px;"
                    " font-weight:bold;"
                    "}"
                    "QPushButton:hover {"
                    " background:#777789;"
                    "}"
                );

                QVBoxLayout* layout =
                    new QVBoxLayout(&dialog);

                QLabel* title =
                    new QLabel(
                        "▣  COOLWALLET ADDRESS BOOK",
                        &dialog
                    );

                title->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:20px;"
                    "font-weight:bold;"
                );

                QLabel* status =
                    new QLabel(
                        "Loading wallet addresses...",
                        &dialog
                    );

                status->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                );

                QListWidget* list =
                    new QListWidget(&dialog);

                QPushButton* createButton =
                    new QPushButton(
                        "+  Create Address",
                        &dialog
                    );

                QPushButton* copyButton =
                    new QPushButton(
                        "Copy Address",
                        &dialog
                    );

                QPushButton* refreshButton =
                    new QPushButton(
                        "Refresh",
                        &dialog
                    );

                QPushButton* closeButton =
                    new QPushButton(
                        "Close",
                        &dialog
                    );

                QHBoxLayout* buttons =
                    new QHBoxLayout();

                buttons->addWidget(createButton);
                buttons->addWidget(copyButton);
                buttons->addWidget(refreshButton);
                buttons->addStretch();
                buttons->addWidget(closeButton);

                layout->addWidget(title);
                layout->addWidget(status);
                layout->addWidget(list, 1);
                layout->addLayout(buttons);

                const auto refreshAddresses =
                    [this, list, status]() {
                        list->clear();

                        status->setText(
                            "Loading wallet addresses..."
                        );

                        QApplication::processEvents();

                        const QString json =
                            runCoolCoinCli(
                                {
                                    "listreceivedbyaddress",
                                    "0",
                                    "true",
                                    "true"
                                },
                                true
                            ).trimmed();

                        if (json.isEmpty()) {
                            status->setStyleSheet(
                                "color:#ff6666;"
                                "font-size:12px;"
                            );

                            status->setText(
                                "Wallet is offline or not loaded."
                            );

                            return;
                        }

                        QJsonParseError error;

                        const QJsonDocument document =
                            QJsonDocument::fromJson(
                                json.toUtf8(),
                                &error
                            );

                        if (
                            error.error !=
                                QJsonParseError::NoError ||
                            !document.isArray()
                        ) {
                            status->setStyleSheet(
                                "color:#ff6666;"
                                "font-size:12px;"
                            );

                            status->setText(
                                "Could not read address data."
                            );

                            return;
                        }

                        const QJsonArray array =
                            document.array();

                        for (
                            const QJsonValue& value :
                            array
                        ) {
                            const QJsonObject object =
                                value.toObject();

                            QString label =
                                object
                                    .value("label")
                                    .toString()
                                    .trimmed();

                            const QString address =
                                object
                                    .value("address")
                                    .toString()
                                    .trimmed();

                            const double amount =
                                object
                                    .value("amount")
                                    .toDouble();

                            if (address.isEmpty()) {
                                continue;
                            }

                            if (label.isEmpty()) {
                                label = "Unlabeled";
                            }

                            QListWidgetItem* item =
                                new QListWidgetItem(
                                    QString(
                                        "%1\n%2\nReceived: %3 COOL"
                                    )
                                        .arg(label)
                                        .arg(address)
                                        .arg(
                                            QString::number(
                                                amount,
                                                'f',
                                                8
                                            )
                                        ),
                                    list
                                );

                            item->setData(
                                Qt::UserRole,
                                address
                            );

                            item->setToolTip(
                                "Double-click to copy address"
                            );
                        }

                        status->setStyleSheet(
                            "color:#00ff66;"
                            "font-size:12px;"
                        );

                        status->setText(
                            QString(
                                "%1 address%2 loaded."
                            )
                                .arg(list->count())
                                .arg(
                                    list->count() == 1
                                        ? ""
                                        : "es"
                                )
                        );

                        if (list->count() > 0) {
                            list->setCurrentRow(0);
                        }
                    };

                connect(
                    refreshButton,
                    &QPushButton::clicked,
                    &dialog,
                    refreshAddresses
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                const auto copySelectedAddress =
                    [list, status]() {
                        QListWidgetItem* item =
                            list->currentItem();

                        if (!item) {
                            status->setStyleSheet(
                                "color:#ffcc55;"
                                "font-size:12px;"
                            );

                            status->setText(
                                "Select an address first."
                            );

                            return;
                        }

                        const QString address =
                            item
                                ->data(Qt::UserRole)
                                .toString();

                        QApplication
                            ::clipboard()
                            ->setText(address);

                        status->setStyleSheet(
                            "color:#00ff66;"
                            "font-size:12px;"
                            "font-weight:bold;"
                        );

                        status->setText(
                            "Address copied to clipboard."
                        );
                    };

                connect(
                    copyButton,
                    &QPushButton::clicked,
                    &dialog,
                    copySelectedAddress
                );

                connect(
                    list,
                    &QListWidget::itemDoubleClicked,
                    &dialog,
                    [
                        copySelectedAddress
                    ](QListWidgetItem*) {
                        copySelectedAddress();
                    }
                );

                connect(
                    createButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        this,
                        &dialog,
                        refreshAddresses,
                        status
                    ]() {
                        bool ok = false;

                        QString label =
                            QInputDialog::getText(
                                &dialog,
                                "Create Cool Coin Address",
                                "Address label:",
                                QLineEdit::Normal,
                                "CoolWallet",
                                &ok
                            ).trimmed();

                        if (!ok) {
                            return;
                        }

                        if (label.isEmpty()) {
                            label = "CoolWallet";
                        }

                        QString newAddress =
                            runCoolCoinCli(
                                {
                                    "getnewaddress",
                                    label
                                },
                                true
                            ).trimmed();

                        newAddress.remove('"');

                        if (newAddress.isEmpty()) {
                            status->setStyleSheet(
                                "color:#ff6666;"
                                "font-size:12px;"
                            );

                            status->setText(
                                "Could not create address."
                            );

                            return;
                        }

                        QApplication
                            ::clipboard()
                            ->setText(newAddress);

                        QMessageBox::information(
                            &dialog,
                            "New Cool Coin Address",
                            QString(
                                "New address created:\n\n"
                                "%1\n\n"
                                "It was copied to the clipboard."
                            ).arg(newAddress)
                        );

                        refreshAddresses();
                    }
                );

                refreshAddresses();
                dialog.exec();
            }
        );
    }

    QPushButton* walletSecurityButton =
        findChild<QPushButton*>("walletSecurityButton");

    if (walletSecurityButton) {
        disconnect(
            walletSecurityButton,
            nullptr,
            this,
            nullptr
        );

        connect(
            walletSecurityButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);

                dialog.setWindowTitle(
                    "CoolWallet Security"
                );

                dialog.resize(720, 560);
                dialog.setModal(true);

                dialog.setStyleSheet(
                    "QDialog {"
                    " background-color:#24134D;"
                    " color:#f0f7ff;"
                    "}"
                    "QLabel {"
                    " color:#f0f7ff;"
                    "}"
                    "QSpinBox {"
                    " min-height:34px;"
                    " background-color:#1B1043;"
                    " color:white;"
                    " border:2px solid #A78BFA;"
                    " border-radius:7px;"
                    " padding:3px 8px;"
                    "}"
                    "QPushButton {"
                    " min-height:38px;"
                    " padding:5px 15px;"
                    " color:#f0f7ff;"
                    " background-color:#555565;"
                    " border:2px solid #A78BFA;"
                    " border-radius:8px;"
                    " font-weight:700;"
                    "}"
                    "QPushButton:hover {"
                    " background-color:#777789;"
                    "}"
                    "QPushButton:pressed {"
                    " background-color:#A78BFA;"
                    " color:#24134D;"
                    "}"
                    "QPushButton:disabled {"
                    " color:#647789;"
                    " background-color:#201047;"
                    " border-color:#61409C;"
                    "}"
                );

                QVBoxLayout* mainLayout =
                    new QVBoxLayout(&dialog);

                mainLayout->setContentsMargins(
                    20,
                    20,
                    20,
                    20
                );

                mainLayout->setSpacing(14);

                QLabel* titleLabel =
                    new QLabel(
                        "🔐  COOLWALLET SECURITY",
                        &dialog
                    );

                titleLabel->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:20px;"
                    "font-weight:800;"
                );

                QLabel* descriptionLabel =
                    new QLabel(
                        "Protect the private keys stored in your "
                        "Cool Coin wallet.",
                        &dialog
                    );

                descriptionLabel->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                );

                QLabel* securityStateLabel =
                    new QLabel(&dialog);

                securityStateLabel->setAlignment(
                    Qt::AlignCenter
                );

                securityStateLabel->setMinimumHeight(58);

                QLabel* walletNameValue =
                    new QLabel("--", &dialog);

                QLabel* walletFormatValue =
                    new QLabel("--", &dialog);

                QLabel* encryptionValue =
                    new QLabel("--", &dialog);

                QLabel* lockValue =
                    new QLabel("--", &dialog);

                QLabel* privateKeysValue =
                    new QLabel("--", &dialog);

                QLabel* descriptorsValue =
                    new QLabel("--", &dialog);

                QLabel* avoidReuseValue =
                    new QLabel("--", &dialog);

                const QList<QLabel*> informationValues = {
                    walletNameValue,
                    walletFormatValue,
                    encryptionValue,
                    lockValue,
                    privateKeysValue,
                    descriptorsValue,
                    avoidReuseValue
                };

                for (QLabel* valueLabel : informationValues) {
                    valueLabel->setStyleSheet(
                        "color:#A78BFA;"
                        "font-weight:700;"
                    );

                    valueLabel->setTextInteractionFlags(
                        Qt::TextSelectableByMouse
                    );
                }

                QFormLayout* informationLayout =
                    new QFormLayout();

                informationLayout->setHorizontalSpacing(28);
                informationLayout->setVerticalSpacing(9);

                informationLayout->addRow(
                    "Wallet:",
                    walletNameValue
                );

                informationLayout->addRow(
                    "Format:",
                    walletFormatValue
                );

                informationLayout->addRow(
                    "Encryption:",
                    encryptionValue
                );

                informationLayout->addRow(
                    "Current status:",
                    lockValue
                );

                informationLayout->addRow(
                    "Private keys:",
                    privateKeysValue
                );

                informationLayout->addRow(
                    "Descriptor wallet:",
                    descriptorsValue
                );

                informationLayout->addRow(
                    "Avoid address reuse:",
                    avoidReuseValue
                );

                QLabel* unlockDurationLabel =
                    new QLabel(
                        "Unlock duration:",
                        &dialog
                    );

                QSpinBox* unlockSeconds =
                    new QSpinBox(&dialog);

                unlockSeconds->setRange(
                    10,
                    86400
                );

                unlockSeconds->setValue(300);
                unlockSeconds->setSuffix(" seconds");

                QHBoxLayout* durationLayout =
                    new QHBoxLayout();

                durationLayout->addWidget(
                    unlockDurationLabel
                );

                durationLayout->addWidget(
                    unlockSeconds,
                    1
                );

                QPushButton* encryptButton =
                    new QPushButton(
                        "🔑  Encrypt Wallet",
                        &dialog
                    );

                QPushButton* unlockButton =
                    new QPushButton(
                        "🔓  Unlock Wallet",
                        &dialog
                    );

                QPushButton* lockButton =
                    new QPushButton(
                        "🔒  Lock Wallet",
                        &dialog
                    );

                QPushButton* changePassphraseButton =
                    new QPushButton(
                        "↻  Change Passphrase",
                        &dialog
                    );

                QPushButton* refreshButton =
                    new QPushButton(
                        "Refresh Status",
                        &dialog
                    );

                QPushButton* closeButton =
                    new QPushButton(
                        "Close",
                        &dialog
                    );

                QHBoxLayout* firstButtonRow =
                    new QHBoxLayout();

                firstButtonRow->addWidget(encryptButton);
                firstButtonRow->addWidget(unlockButton);
                firstButtonRow->addWidget(lockButton);

                QHBoxLayout* secondButtonRow =
                    new QHBoxLayout();

                secondButtonRow->addWidget(
                    changePassphraseButton
                );

                secondButtonRow->addStretch();
                secondButtonRow->addWidget(refreshButton);
                secondButtonRow->addWidget(closeButton);

                QLabel* messageLabel =
                    new QLabel(&dialog);

                messageLabel->setWordWrap(true);
                messageLabel->setMinimumHeight(42);

                messageLabel->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                    "padding:6px;"
                );

                mainLayout->addWidget(titleLabel);
                mainLayout->addWidget(descriptionLabel);
                mainLayout->addWidget(securityStateLabel);
                mainLayout->addLayout(informationLayout);
                mainLayout->addSpacing(4);
                mainLayout->addLayout(durationLayout);
                mainLayout->addSpacing(4);
                mainLayout->addLayout(firstButtonRow);
                mainLayout->addLayout(secondButtonRow);
                mainLayout->addWidget(messageLabel);
                mainLayout->addStretch();

                const auto refreshSecurityStatus =
                    [
                        this,
                        securityStateLabel,
                        walletNameValue,
                        walletFormatValue,
                        encryptionValue,
                        lockValue,
                        privateKeysValue,
                        descriptorsValue,
                        avoidReuseValue,
                        encryptButton,
                        unlockButton,
                        lockButton,
                        changePassphraseButton,
                        unlockSeconds,
                        messageLabel
                    ]() {
                        messageLabel->setStyleSheet(
                            "color:#a8bdd0;"
                            "font-size:12px;"
                            "padding:6px;"
                        );

                        messageLabel->setText(
                            "Reading wallet security status..."
                        );

                        QApplication::processEvents();

                        const QString walletInfo =
                            runCoolCoinCli(
                                {
                                    "getwalletinfo"
                                },
                                true
                            ).trimmed();

                        if (walletInfo.isEmpty()) {
                            securityStateLabel->setText(
                                "⚠ WALLET OFFLINE"
                            );

                            securityStateLabel->setStyleSheet(
                                "color:#ff6666;"
                                "background:#2b1117;"
                                "border:2px solid #ff5555;"
                                "border-radius:9px;"
                                "font-size:17px;"
                                "font-weight:800;"
                            );

                            walletNameValue->setText("--");
                            walletFormatValue->setText("--");
                            encryptionValue->setText("--");
                            lockValue->setText("--");
                            privateKeysValue->setText("--");
                            descriptorsValue->setText("--");
                            avoidReuseValue->setText("--");

                            encryptButton->setEnabled(false);
                            unlockButton->setEnabled(false);
                            lockButton->setEnabled(false);

                            changePassphraseButton
                                ->setEnabled(false);

                            unlockSeconds->setEnabled(false);

                            messageLabel->setStyleSheet(
                                "color:#ff7777;"
                                "font-size:12px;"
                                "padding:6px;"
                            );

                            messageLabel->setText(
                                "The wallet is offline or the "
                                "coolwallet wallet is not loaded."
                            );

                            return;
                        }

                        QJsonParseError parseError;

                        const QJsonDocument document =
                            QJsonDocument::fromJson(
                                walletInfo.toUtf8(),
                                &parseError
                            );

                        if (
                            parseError.error !=
                                QJsonParseError::NoError ||
                            !document.isObject()
                        ) {
                            securityStateLabel->setText(
                                "⚠ STATUS ERROR"
                            );

                            securityStateLabel->setStyleSheet(
                                "color:#ffcc55;"
                                "background:#29220d;"
                                "border:2px solid #ffcc55;"
                                "border-radius:9px;"
                                "font-size:17px;"
                                "font-weight:800;"
                            );

                            messageLabel->setText(
                                "CoolWallet could not parse the "
                                "wallet security information."
                            );

                            return;
                        }

                        const QJsonObject object =
                            document.object();

                        const bool privateKeysEnabled =
                            object
                                .value("private_keys_enabled")
                                .toBool();

                        /*
                         * Bitcoin-derived wallet RPC only includes
                         * unlocked_until when the wallet is encrypted.
                         */
                        const bool encrypted =
                            object.contains(
                                "unlocked_until"
                            );

                        const qint64 unlockedUntil =
                            object
                                .value("unlocked_until")
                                .toVariant()
                                .toLongLong();

                        const qint64 currentTime =
                            QDateTime
                                ::currentSecsSinceEpoch();

                        const bool unlocked =
                            encrypted &&
                            unlockedUntil > currentTime;

                        walletNameValue->setText(
                            object
                                .value("walletname")
                                .toString()
                        );

                        walletFormatValue->setText(
                            object
                                .value("format")
                                .toString()
                        );

                        encryptionValue->setText(
                            encrypted
                                ? "Encrypted"
                                : "Not encrypted"
                        );

                        if (!encrypted) {
                            lockValue->setText(
                                "No passphrase protection"
                            );
                        } else if (unlocked) {
                            const QDateTime unlockTime =
                                QDateTime
                                    ::fromSecsSinceEpoch(
                                        unlockedUntil
                                    );

                            lockValue->setText(
                                QString(
                                    "Unlocked until %1"
                                ).arg(
                                    unlockTime.toString(
                                        "MM/dd/yyyy hh:mm:ss"
                                    )
                                )
                            );
                        } else {
                            lockValue->setText("Locked");
                        }

                        privateKeysValue->setText(
                            privateKeysEnabled
                                ? "Enabled"
                                : "Disabled"
                        );

                        descriptorsValue->setText(
                            object
                                .value("descriptors")
                                .toBool()
                                ? "Yes"
                                : "No"
                        );

                        avoidReuseValue->setText(
                            object
                                .value("avoid_reuse")
                                .toBool()
                                ? "Enabled"
                                : "Disabled"
                        );

                        if (!encrypted) {
                            securityStateLabel->setText(
                                "⚠ WALLET NOT ENCRYPTED"
                            );

                            securityStateLabel->setStyleSheet(
                                "color:#ffcc55;"
                                "background:#29220d;"
                                "border:2px solid #ffcc55;"
                                "border-radius:9px;"
                                "font-size:17px;"
                                "font-weight:800;"
                            );
                        } else if (unlocked) {
                            securityStateLabel->setText(
                                "🔓 WALLET UNLOCKED"
                            );

                            securityStateLabel->setStyleSheet(
                                "color:#ffcc55;"
                                "background:#29220d;"
                                "border:2px solid #ffcc55;"
                                "border-radius:9px;"
                                "font-size:17px;"
                                "font-weight:800;"
                            );
                        } else {
                            securityStateLabel->setText(
                                "🔒 WALLET ENCRYPTED AND LOCKED"
                            );

                            securityStateLabel->setStyleSheet(
                                "color:#00ff66;"
                                "background:#092317;"
                                "border:2px solid #00cc55;"
                                "border-radius:9px;"
                                "font-size:17px;"
                                "font-weight:800;"
                            );
                        }

                        encryptButton->setEnabled(
                            !encrypted &&
                            privateKeysEnabled
                        );

                        unlockButton->setEnabled(
                            encrypted &&
                            !unlocked
                        );

                        lockButton->setEnabled(
                            encrypted &&
                            unlocked
                        );

                        changePassphraseButton->setEnabled(
                            encrypted
                        );

                        unlockSeconds->setEnabled(
                            encrypted &&
                            !unlocked
                        );

                        messageLabel->setText(
                            "Wallet security status updated."
                        );
                    };

                connect(
                    refreshButton,
                    &QPushButton::clicked,
                    &dialog,
                    refreshSecurityStatus
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                connect(
                    encryptButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        this,
                        &dialog,
                        refreshSecurityStatus,
                        messageLabel
                    ]() {
                        bool firstAccepted = false;

                        const QString passphrase =
                            QInputDialog::getText(
                                &dialog,
                                "Encrypt CoolWallet",
                                "Enter a new wallet passphrase:",
                                QLineEdit::Password,
                                QString(),
                                &firstAccepted
                            );

                        if (!firstAccepted) {
                            return;
                        }

                        if (passphrase.length() < 8) {
                            QMessageBox::warning(
                                &dialog,
                                "Passphrase Too Short",
                                "Use a passphrase containing at "
                                "least 8 characters."
                            );

                            return;
                        }

                        bool confirmationAccepted = false;

                        const QString confirmation =
                            QInputDialog::getText(
                                &dialog,
                                "Confirm Wallet Passphrase",
                                "Enter the same passphrase again:",
                                QLineEdit::Password,
                                QString(),
                                &confirmationAccepted
                            );

                        if (!confirmationAccepted) {
                            return;
                        }

                        if (passphrase != confirmation) {
                            QMessageBox::warning(
                                &dialog,
                                "Passphrases Do Not Match",
                                "The two passphrases were different."
                            );

                            return;
                        }

                        const QMessageBox::StandardButton choice =
                            QMessageBox::warning(
                                &dialog,
                                "Encrypt CoolWallet",
                                "Encrypting the wallet will shut "
                                "down the Cool Coin node.\n\n"
                                "Write down the passphrase and keep "
                                "it somewhere safe. A forgotten "
                                "passphrase cannot be recovered.\n\n"
                                "Continue with wallet encryption?",
                                QMessageBox::Yes |
                                QMessageBox::No,
                                QMessageBox::No
                            );

                        if (choice != QMessageBox::Yes) {
                            return;
                        }

                        messageLabel->setText(
                            "Encrypting wallet..."
                        );

                        QApplication::processEvents();

                        const QString result =
                            runCoolCoinCli(
                                {
                                    "encryptwallet",
                                    passphrase
                                },
                                true
                            ).trimmed();

                        QMessageBox::information(
                            &dialog,
                            "Wallet Encryption Requested",
                            result.isEmpty()
                                ? QString(
                                    "The encryption command was "
                                    "submitted.\n\n"
                                    "Close CoolWallet, restart the "
                                    "node, and reopen CoolWallet."
                                )
                                : QString(
                                    "%1\n\n"
                                    "The Cool Coin node normally "
                                    "shuts down after encryption. "
                                    "Restart CoolWallet afterward."
                                ).arg(result)
                        );

                        refreshSecurityStatus();
                    }
                );

                connect(
                    unlockButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        this,
                        &dialog,
                        refreshSecurityStatus,
                        unlockSeconds,
                        messageLabel
                    ]() {
                        bool accepted = false;

                        const QString passphrase =
                            QInputDialog::getText(
                                &dialog,
                                "Unlock CoolWallet",
                                "Wallet passphrase:",
                                QLineEdit::Password,
                                QString(),
                                &accepted
                            );

                        if (!accepted) {
                            return;
                        }

                        if (passphrase.isEmpty()) {
                            QMessageBox::warning(
                                &dialog,
                                "Unlock Wallet",
                                "Enter the wallet passphrase."
                            );

                            return;
                        }

                        messageLabel->setText(
                            "Unlocking wallet..."
                        );

                        QApplication::processEvents();

                        runCoolCoinCli(
                            {
                                "walletpassphrase",
                                passphrase,
                                QString::number(
                                    unlockSeconds->value()
                                )
                            },
                            true
                        );

                        /*
                         * Commands returning JSON null may produce no
                         * standard output, so verify success by reading
                         * getwalletinfo again.
                         */
                        refreshSecurityStatus();
                    }
                );

                connect(
                    lockButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        this,
                        refreshSecurityStatus,
                        messageLabel
                    ]() {
                        messageLabel->setText(
                            "Locking wallet..."
                        );

                        QApplication::processEvents();

                        runCoolCoinCli(
                            {
                                "walletlock"
                            },
                            true
                        );

                        refreshSecurityStatus();
                    }
                );

                connect(
                    changePassphraseButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        this,
                        &dialog,
                        refreshSecurityStatus,
                        messageLabel
                    ]() {
                        bool oldAccepted = false;

                        const QString oldPassphrase =
                            QInputDialog::getText(
                                &dialog,
                                "Change Wallet Passphrase",
                                "Current wallet passphrase:",
                                QLineEdit::Password,
                                QString(),
                                &oldAccepted
                            );

                        if (!oldAccepted) {
                            return;
                        }

                        bool newAccepted = false;

                        const QString newPassphrase =
                            QInputDialog::getText(
                                &dialog,
                                "New Wallet Passphrase",
                                "New wallet passphrase:",
                                QLineEdit::Password,
                                QString(),
                                &newAccepted
                            );

                        if (!newAccepted) {
                            return;
                        }

                        if (newPassphrase.length() < 8) {
                            QMessageBox::warning(
                                &dialog,
                                "Passphrase Too Short",
                                "Use a passphrase containing at "
                                "least 8 characters."
                            );

                            return;
                        }

                        bool confirmationAccepted = false;

                        const QString confirmation =
                            QInputDialog::getText(
                                &dialog,
                                "Confirm New Passphrase",
                                "Enter the new passphrase again:",
                                QLineEdit::Password,
                                QString(),
                                &confirmationAccepted
                            );

                        if (!confirmationAccepted) {
                            return;
                        }

                        if (newPassphrase != confirmation) {
                            QMessageBox::warning(
                                &dialog,
                                "Passphrases Do Not Match",
                                "The new passphrases were different."
                            );

                            return;
                        }

                        messageLabel->setText(
                            "Changing wallet passphrase..."
                        );

                        QApplication::processEvents();

                        runCoolCoinCli(
                            {
                                "walletpassphrasechange",
                                oldPassphrase,
                                newPassphrase
                            },
                            true
                        );

                        refreshSecurityStatus();
                    }
                );

                refreshSecurityStatus();
                dialog.exec();
            }
        );
    }

    QPushButton* settingsButton =
        findChild<QPushButton*>("settingsButton");

    if (settingsButton) {
        disconnect(
            settingsButton,
            nullptr,
            this,
            nullptr
        );

        connect(
            settingsButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);

                dialog.setWindowTitle(
                    "CoolWallet Settings"
                );

                dialog.resize(800, 650);
                dialog.setModal(true);

                dialog.setStyleSheet(
                    "QDialog {"
                    " background-color:#24134D;"
                    " color:#f0f7ff;"
                    "}"
                    "QLabel {"
                    " color:#f0f7ff;"
                    "}"
                    "QTextBrowser {"
                    " background-color:#1B1043;"
                    " color:#f0f7ff;"
                    " border:2px solid #A78BFA;"
                    " border-radius:10px;"
                    " padding:12px;"
                    " selection-background-color:#A78BFA;"
                    " selection-color:#24134D;"
                    "}"
                    "QPushButton {"
                    " min-height:38px;"
                    " padding:5px 14px;"
                    " color:#f0f7ff;"
                    " background-color:#555565;"
                    " border:2px solid #A78BFA;"
                    " border-radius:8px;"
                    " font-weight:700;"
                    "}"
                    "QPushButton:hover {"
                    " background-color:#777789;"
                    "}"
                    "QPushButton:pressed {"
                    " background-color:#A78BFA;"
                    " color:#24134D;"
                    "}"
                );

                QVBoxLayout* mainLayout =
                    new QVBoxLayout(&dialog);

                mainLayout->setContentsMargins(
                    18,
                    18,
                    18,
                    18
                );

                mainLayout->setSpacing(12);

                QLabel* titleLabel =
                    new QLabel(
                        "⚙  COOLWALLET SETTINGS",
                        &dialog
                    );

                titleLabel->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:20px;"
                    "font-weight:800;"
                );

                QLabel* subtitleLabel =
                    new QLabel(
                        "Portable wallet, node and network "
                        "configuration",
                        &dialog
                    );

                subtitleLabel->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                );

                QLabel* statusLabel =
                    new QLabel(
                        "Reading CoolWallet settings...",
                        &dialog
                    );

                statusLabel->setWordWrap(true);

                statusLabel->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                );

                QTextBrowser* settingsBrowser =
                    new QTextBrowser(&dialog);

                settingsBrowser->setReadOnly(true);

                settingsBrowser->setTextInteractionFlags(
                    Qt::TextSelectableByMouse |
                    Qt::LinksAccessibleByMouse
                );

                QPushButton* openDataButton =
                    new QPushButton(
                        "Open Data Folder",
                        &dialog
                    );

                QPushButton* openConfigButton =
                    new QPushButton(
                        "Open Config Folder",
                        &dialog
                    );

                QPushButton* copyDiagnosticsButton =
                    new QPushButton(
                        "Copy Diagnostics",
                        &dialog
                    );

                QPushButton* refreshButton =
                    new QPushButton(
                        "Refresh",
                        &dialog
                    );

                QPushButton* closeButton =
                    new QPushButton(
                        "Close",
                        &dialog
                    );

                QHBoxLayout* firstButtonRow =
                    new QHBoxLayout();

                firstButtonRow->addWidget(openDataButton);
                firstButtonRow->addWidget(openConfigButton);
                firstButtonRow->addWidget(
                    copyDiagnosticsButton
                );

                QHBoxLayout* secondButtonRow =
                    new QHBoxLayout();

                secondButtonRow->addWidget(refreshButton);
                secondButtonRow->addStretch();
                secondButtonRow->addWidget(closeButton);

                mainLayout->addWidget(titleLabel);
                mainLayout->addWidget(subtitleLabel);
                mainLayout->addWidget(statusLabel);
                mainLayout->addWidget(settingsBrowser, 1);
                mainLayout->addLayout(firstButtonRow);
                mainLayout->addLayout(secondButtonRow);

                const QString applicationDirectory =
                    QCoreApplication::applicationDirPath();

                const QString portableDataDirectory =
                    qEnvironmentVariable("COOLCOIN_DATADIR",
                        QDir(applicationDirectory)
                            .filePath("data"));

                const QString configurationPath =
                    qEnvironmentVariable("COOLCOIN_CONF",
                        QDir(portableDataDirectory)
                            .filePath("coolcoin.conf"));

                QString* diagnosticsText =
                    new QString();

                connect(
                    &dialog,
                    &QDialog::finished,
                    &dialog,
                    [diagnosticsText]() {
                        delete diagnosticsText;
                    }
                );

                const auto refreshSettings =
                    [
                        this,
                        settingsBrowser,
                        statusLabel,
                        diagnosticsText,
                        applicationDirectory,
                        portableDataDirectory,
                        configurationPath
                    ]() {
                        statusLabel->setStyleSheet(
                            "color:#a8bdd0;"
                            "font-size:12px;"
                        );

                        statusLabel->setText(
                            "Reading CoolWallet settings..."
                        );

                        QApplication::processEvents();

                        QString rpcPort = "6463";
                        QString networkPort = "6464";
                        QString serverSetting = "Unknown";
                        QString listeningSetting = "Unknown";
                        QString transactionIndex = "Unknown";
                        QStringList configuredPeers;

                        QFile configurationFile(
                            configurationPath
                        );

                        if (
                            configurationFile.open(
                                QIODevice::ReadOnly |
                                QIODevice::Text
                            )
                        ) {
                            QTextStream stream(
                                &configurationFile
                            );

                            while (!stream.atEnd()) {
                                QString line =
                                    stream
                                        .readLine()
                                        .trimmed();

                                if (
                                    line.isEmpty() ||
                                    line.startsWith("#")
                                ) {
                                    continue;
                                }

                                const int separator =
                                    line.indexOf('=');

                                if (separator < 1) {
                                    continue;
                                }

                                const QString key =
                                    line
                                        .left(separator)
                                        .trimmed()
                                        .toLower();

                                const QString value =
                                    line
                                        .mid(separator + 1)
                                        .trimmed();

                                /*
                                 * Never display or copy authentication
                                 * information from coolcoin.conf.
                                 */
                                if (
                                    key == "rpcuser" ||
                                    key == "rpcpassword" ||
                                    key == "rpcauth"
                                ) {
                                    continue;
                                }

                                if (key == "rpcport") {
                                    rpcPort = value;
                                } else if (key == "port") {
                                    networkPort = value;
                                } else if (key == "server") {
                                    serverSetting =
                                        value == "1"
                                            ? "Enabled"
                                            : "Disabled";
                                } else if (key == "listen") {
                                    listeningSetting =
                                        value == "1"
                                            ? "Enabled"
                                            : "Disabled";
                                } else if (key == "txindex") {
                                    transactionIndex =
                                        value == "1"
                                            ? "Enabled"
                                            : "Disabled";
                                } else if (key == "addnode") {
                                    configuredPeers.append(
                                        value
                                    );
                                }
                            }

                            configurationFile.close();
                        }

                        QString walletName = "Not loaded";
                        QString walletFormat = "--";
                        QString blockHeight = "--";
                        QString headerHeight = "--";
                        QString connectionCount = "--";
                        QString nodeVersion = "--";
                        QString initialBlockDownload = "--";

                        const QString walletInfoJson =
                            runCoolCoinCli(
                                {
                                    "getwalletinfo"
                                },
                                true
                            ).trimmed();

                        if (!walletInfoJson.isEmpty()) {
                            const QJsonDocument walletDocument =
                                QJsonDocument::fromJson(
                                    walletInfoJson.toUtf8()
                                );

                            if (walletDocument.isObject()) {
                                const QJsonObject walletObject =
                                    walletDocument.object();

                                walletName =
                                    walletObject
                                        .value("walletname")
                                        .toString();

                                walletFormat =
                                    walletObject
                                        .value("format")
                                        .toString();
                            }
                        }

                        const QString blockchainInfoJson =
                            runCoolCoinCli(
                                {
                                    "getblockchaininfo"
                                }
                            ).trimmed();

                        if (!blockchainInfoJson.isEmpty()) {
                            const QJsonDocument chainDocument =
                                QJsonDocument::fromJson(
                                    blockchainInfoJson.toUtf8()
                                );

                            if (chainDocument.isObject()) {
                                const QJsonObject chainObject =
                                    chainDocument.object();

                                blockHeight =
                                    QString::number(
                                        chainObject
                                            .value("blocks")
                                            .toVariant()
                                            .toLongLong()
                                    );

                                headerHeight =
                                    QString::number(
                                        chainObject
                                            .value("headers")
                                            .toVariant()
                                            .toLongLong()
                                    );

                                initialBlockDownload =
                                    chainObject
                                        .value(
                                            "initialblockdownload"
                                        )
                                        .toBool()
                                        ? "Yes"
                                        : "No";
                            }
                        }

                        const QString networkInfoJson =
                            runCoolCoinCli(
                                {
                                    "getnetworkinfo"
                                }
                            ).trimmed();

                        if (!networkInfoJson.isEmpty()) {
                            const QJsonDocument networkDocument =
                                QJsonDocument::fromJson(
                                    networkInfoJson.toUtf8()
                                );

                            if (networkDocument.isObject()) {
                                const QJsonObject networkObject =
                                    networkDocument.object();

                                nodeVersion =
                                    networkObject
                                        .value("subversion")
                                        .toString();

                                connectionCount =
                                    QString::number(
                                        networkObject
                                            .value("connections")
                                            .toInt()
                                    );
                            }
                        }

                        QString peersHtml;

                        if (configuredPeers.isEmpty()) {
                            peersHtml =
                                "<span style='color:#888888;'>"
                                "No addnode entries found"
                                "</span>";
                        } else {
                            for (
                                const QString& peer :
                                configuredPeers
                            ) {
                                peersHtml +=
                                    QString(
                                        "<div style='"
                                        "color:#A78BFA;"
                                        "font-family:monospace;"
                                        "padding:2px 0;"
                                        "'>%1</div>"
                                    ).arg(
                                        peer.toHtmlEscaped()
                                    );
                            }
                        }

                        const QString html =
                            QString(
                                "<html>"
                                "<body style='"
                                "background:#1B1043;"
                                "color:#f0f7ff;"
                                "font-family:sans-serif;"
                                "'>"

                                "<div style='"
                                "color:#A78BFA;"
                                "font-size:15px;"
                                "font-weight:bold;"
                                "margin-bottom:10px;"
                                "'>PORTABLE FILE LOCATIONS</div>"

                                "<table width='100%' "
                                "cellpadding='6'>"
                                "<tr>"
                                "<td width='190' "
                                "style='color:#a8bdd0;'>"
                                "Application folder</td>"
                                "<td style='"
                                "color:white;"
                                "font-family:monospace;"
                                "'>%1</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Data folder</td>"
                                "<td style='"
                                "color:white;"
                                "font-family:monospace;"
                                "'>%2</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Configuration file</td>"
                                "<td style='"
                                "color:white;"
                                "font-family:monospace;"
                                "'>%3</td>"
                                "</tr>"
                                "</table>"

                                "<hr style='"
                                "border:0;"
                                "border-top:1px solid #27445d;"
                                "margin:14px 0;"
                                "'>"

                                "<div style='"
                                "color:#A78BFA;"
                                "font-size:15px;"
                                "font-weight:bold;"
                                "margin-bottom:10px;"
                                "'>WALLET STATUS</div>"

                                "<table width='100%' "
                                "cellpadding='6'>"
                                "<tr>"
                                "<td width='190' "
                                "style='color:#a8bdd0;'>"
                                "Active wallet</td>"
                                "<td style='color:#00ff66;'>"
                                "%4</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Wallet format</td>"
                                "<td>%5</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Block height</td>"
                                "<td>%6</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Header height</td>"
                                "<td>%7</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Initial block download</td>"
                                "<td>%8</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Node connections</td>"
                                "<td>%9</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Node version</td>"
                                "<td>%10</td>"
                                "</tr>"
                                "</table>"

                                "<hr style='"
                                "border:0;"
                                "border-top:1px solid #27445d;"
                                "margin:14px 0;"
                                "'>"

                                "<div style='"
                                "color:#A78BFA;"
                                "font-size:15px;"
                                "font-weight:bold;"
                                "margin-bottom:10px;"
                                "'>NETWORK SETTINGS</div>"

                                "<table width='100%' "
                                "cellpadding='6'>"
                                "<tr>"
                                "<td width='190' "
                                "style='color:#a8bdd0;'>"
                                "RPC port</td>"
                                "<td>%11</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Network port</td>"
                                "<td>%12</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "RPC server</td>"
                                "<td>%13</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Listening</td>"
                                "<td>%14</td>"
                                "</tr>"

                                "<tr>"
                                "<td style='color:#a8bdd0;'>"
                                "Transaction index</td>"
                                "<td>%15</td>"
                                "</tr>"
                                "</table>"

                                "<div style='"
                                "color:#a8bdd0;"
                                "margin-top:12px;"
                                "margin-bottom:5px;"
                                "'>Configured peers</div>"

                                "%16"

                                "<div style='"
                                "color:#70889d;"
                                "font-size:11px;"
                                "margin-top:18px;"
                                "'>"
                                "RPC authentication values are "
                                "intentionally hidden."
                                "</div>"

                                "</body>"
                                "</html>"
                            )
                                .arg(
                                    applicationDirectory
                                        .toHtmlEscaped()
                                )
                                .arg(
                                    portableDataDirectory
                                        .toHtmlEscaped()
                                )
                                .arg(
                                    configurationPath
                                        .toHtmlEscaped()
                                )
                                .arg(
                                    walletName.toHtmlEscaped()
                                )
                                .arg(
                                    walletFormat.toHtmlEscaped()
                                )
                                .arg(blockHeight)
                                .arg(headerHeight)
                                .arg(initialBlockDownload)
                                .arg(connectionCount)
                                .arg(
                                    nodeVersion.toHtmlEscaped()
                                )
                                .arg(rpcPort.toHtmlEscaped())
                                .arg(
                                    networkPort.toHtmlEscaped()
                                )
                                .arg(serverSetting)
                                .arg(listeningSetting)
                                .arg(transactionIndex)
                                .arg(peersHtml);

                        settingsBrowser->setHtml(html);

                        *diagnosticsText =
                            QString(
                                "CoolWallet Diagnostics\n"
                                "======================\n"
                                "Application folder: %1\n"
                                "Data folder: %2\n"
                                "Configuration file: %3\n"
                                "Wallet: %4\n"
                                "Wallet format: %5\n"
                                "Block height: %6\n"
                                "Header height: %7\n"
                                "Initial block download: %8\n"
                                "Connections: %9\n"
                                "Node version: %10\n"
                                "RPC port: %11\n"
                                "Network port: %12\n"
                                "RPC server: %13\n"
                                "Listening: %14\n"
                                "Transaction index: %15\n"
                                "Configured peers: %16\n"
                            )
                                .arg(applicationDirectory)
                                .arg(portableDataDirectory)
                                .arg(configurationPath)
                                .arg(walletName)
                                .arg(walletFormat)
                                .arg(blockHeight)
                                .arg(headerHeight)
                                .arg(initialBlockDownload)
                                .arg(connectionCount)
                                .arg(nodeVersion)
                                .arg(rpcPort)
                                .arg(networkPort)
                                .arg(serverSetting)
                                .arg(listeningSetting)
                                .arg(transactionIndex)
                                .arg(
                                    configuredPeers.isEmpty()
                                        ? "None"
                                        : configuredPeers.join(", ")
                                );

                        statusLabel->setStyleSheet(
                            "color:#00ff66;"
                            "font-size:12px;"
                            "font-weight:700;"
                        );

                        statusLabel->setText(
                            "Settings and node status updated."
                        );
                    };

                connect(
                    refreshButton,
                    &QPushButton::clicked,
                    &dialog,
                    refreshSettings
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                connect(
                    openDataButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        &dialog,
                        portableDataDirectory
                    ]() {
                        if (
                            !QDir(
                                portableDataDirectory
                            ).exists()
                        ) {
                            QMessageBox::warning(
                                &dialog,
                                "Open Data Folder",
                                QString(
                                    "The data folder does not "
                                    "exist:\n\n%1"
                                ).arg(
                                    portableDataDirectory
                                )
                            );

                            return;
                        }

                        QDesktopServices::openUrl(
                            QUrl::fromLocalFile(
                                portableDataDirectory
                            )
                        );
                    }
                );

                connect(
                    openConfigButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        &dialog,
                        configurationPath
                    ]() {
                        const QFileInfo configInfo(
                            configurationPath
                        );

                        if (!configInfo.exists()) {
                            QMessageBox::warning(
                                &dialog,
                                "Open Config Folder",
                                QString(
                                    "The configuration file does "
                                    "not exist:\n\n%1"
                                ).arg(configurationPath)
                            );

                            return;
                        }

                        QDesktopServices::openUrl(
                            QUrl::fromLocalFile(
                                configInfo.absolutePath()
                            )
                        );
                    }
                );

                connect(
                    copyDiagnosticsButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        diagnosticsText,
                        statusLabel
                    ]() {
                        QApplication
                            ::clipboard()
                            ->setText(
                                *diagnosticsText
                            );

                        statusLabel->setStyleSheet(
                            "color:#00ff66;"
                            "font-size:12px;"
                            "font-weight:700;"
                        );

                        statusLabel->setText(
                            "Safe diagnostics copied. RPC "
                            "credentials were not included."
                        );
                    }
                );

                refreshSettings();
                dialog.exec();
            }
        );
    }

    QPushButton* helpButton =
        findChild<QPushButton*>("helpButton");

    if (helpButton) {
        disconnect(
            helpButton,
            nullptr,
            this,
            nullptr
        );

        connect(
            helpButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);

                dialog.setWindowTitle(
                    "CoolWallet Help"
                );

                dialog.resize(900, 720);
                dialog.setModal(true);

                dialog.setStyleSheet(
                    "QDialog {"
                    " background-color:#24134D;"
                    " color:#f0f7ff;"
                    "}"
                    "QLabel {"
                    " color:#f0f7ff;"
                    "}"
                    "QTextBrowser {"
                    " background-color:#1B1043;"
                    " color:#f0f7ff;"
                    " border:2px solid #A78BFA;"
                    " border-radius:10px;"
                    " padding:14px;"
                    " selection-background-color:#A78BFA;"
                    " selection-color:#24134D;"
                    "}"
                    "QPushButton {"
                    " min-height:38px;"
                    " padding:5px 15px;"
                    " color:#f0f7ff;"
                    " background-color:#555565;"
                    " border:2px solid #A78BFA;"
                    " border-radius:8px;"
                    " font-weight:700;"
                    "}"
                    "QPushButton:hover {"
                    " background-color:#777789;"
                    "}"
                    "QPushButton:pressed {"
                    " background-color:#A78BFA;"
                    " color:#24134D;"
                    "}"
                );

                QVBoxLayout* mainLayout =
                    new QVBoxLayout(&dialog);

                mainLayout->setContentsMargins(
                    18,
                    18,
                    18,
                    18
                );

                mainLayout->setSpacing(12);

                QLabel* titleLabel =
                    new QLabel(
                        "❓  COOLWALLET HELP CENTER",
                        &dialog
                    );

                titleLabel->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:21px;"
                    "font-weight:800;"
                );

                QLabel* subtitleLabel =
                    new QLabel(
                        "Learn how to use your Cool Coin wallet, "
                        "node and mining controls.",
                        &dialog
                    );

                subtitleLabel->setStyleSheet(
                    "color:#a8bdd0;"
                    "font-size:12px;"
                );

                QTextBrowser* helpBrowser =
                    new QTextBrowser(&dialog);

                helpBrowser->setOpenExternalLinks(true);

                helpBrowser->setTextInteractionFlags(
                    Qt::TextSelectableByMouse |
                    Qt::LinksAccessibleByMouse
                );

                const QString helpHtml =
                    QString(
                        "<html>"
                        "<body style='"
                        "background:#1B1043;"
                        "color:#f0f7ff;"
                        "font-family:sans-serif;"
                        "font-size:13px;"
                        "line-height:1.4;"
                        "'>"

                        "<div style='"
                        "background:#0d2031;"
                        "border:1px solid #A78BFA;"
                        "border-radius:8px;"
                        "padding:12px;"
                        "margin-bottom:14px;"
                        "'>"
                        "<span style='"
                        "color:#A78BFA;"
                        "font-size:16px;"
                        "font-weight:bold;"
                        "'>Getting Started</span>"
                        "<p>"
                        "CoolWallet automatically starts the Cool Coin "
                        "node, loads the <b>coolwallet</b> wallet and "
                        "connects to configured Cool Chain peers."
                        "</p>"
                        "<p>"
                        "Wait until the wallet shows <b>Connected</b> "
                        "and the block height matches the network before "
                        "sending funds or starting mining."
                        "</p>"
                        "</div>"

                        "<h2 style='color:#A78BFA;'>Dashboard</h2>"
                        "<p>"
                        "The dashboard shows your total balance, "
                        "available balance, immature mining rewards, "
                        "current block height, latest block, network "
                        "hashrate, circulating supply and next halving."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Send COOL</h2>"
                        "<ol>"
                        "<li>Click <b>Send</b>.</li>"
                        "<li>Enter a valid Cool Coin address.</li>"
                        "<li>Enter the amount of COOL.</li>"
                        "<li>Review the address and amount carefully.</li>"
                        "<li>Confirm the transaction.</li>"
                        "</ol>"
                        "<p style='color:#ffcc55;'>"
                        "Cool Coin transactions cannot be reversed after "
                        "they are broadcast."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Receive COOL</h2>"
                        "<ol>"
                        "<li>Click <b>Receive</b> or open the Address Book.</li>"
                        "<li>Create a new receiving address.</li>"
                        "<li>Add a useful label.</li>"
                        "<li>Copy the address and send it to the payer.</li>"
                        "</ol>"
                        "<p>"
                        "You may create multiple receiving addresses. "
                        "Using a separate address for each person or "
                        "purpose makes wallet activity easier to track."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Transaction History</h2>"
                        "<p>"
                        "The Transaction History panel shows received, "
                        "sent and mined transactions along with amounts, "
                        "dates and confirmation status."
                        "</p>"
                        "<p>"
                        "New transactions may show as unconfirmed until "
                        "they are included in a Cool Chain block."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Address Book</h2>"
                        "<p>"
                        "The Address Book lists wallet receiving "
                        "addresses, labels and received amounts. Use its "
                        "buttons to create, copy or refresh addresses."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Wallet Security</h2>"
                        "<p>"
                        "Use Wallet Security to encrypt, unlock, lock or "
                        "change the passphrase for the active wallet."
                        "</p>"
                        "<ul>"
                        "<li><b>Encrypt Wallet:</b> protects private keys "
                        "with a passphrase.</li>"
                        "<li><b>Unlock Wallet:</b> temporarily enables "
                        "operations requiring private keys.</li>"
                        "<li><b>Lock Wallet:</b> immediately ends the "
                        "temporary unlock period.</li>"
                        "<li><b>Change Passphrase:</b> replaces the current "
                        "wallet passphrase.</li>"
                        "</ul>"
                        "<p style='color:#ff6666;font-weight:bold;'>"
                        "A forgotten wallet passphrase cannot be recovered."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Mining</h2>"
                        "<p>"
                        "CoolWallet uses the included ckpool and CPU miner "
                        "to perform SHA-256d solo mining."
                        "</p>"
                        "<p>"
                        "The mining panel displays miner status, current "
                        "hashrate and mining activity. When your miner "
                        "finds a valid block, the block reward is sent to "
                        "the mining address configured for your wallet."
                        "</p>"
                        "<p style='color:#ffcc55;'>"
                        "Mining rewards remain immature until the required "
                        "number of Cool Chain confirmations has passed."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Settings</h2>"
                        "<p>"
                        "The Settings panel displays the active portable "
                        "folders, configuration path, wallet name, block "
                        "height, connection count, ports and configured peers."
                        "</p>"
                        "<p>"
                        "Copy Diagnostics creates a safe report that omits "
                        "RPC usernames, passwords and authentication values."
                        "</p>"

                        "<h2 style='color:#A78BFA;'>Portable Wallet Files</h2>"
                        "<p>"
                        "CoolWallet stores its portable blockchain, "
                        "configuration and wallets inside the folder "
                        "containing the application."
                        "</p>"
                        "<table width='100%' cellpadding='6' style='"
                        "border-collapse:collapse;"
                        "background:#0d2031;"
                        "'>"
                        "<tr>"
                        "<td style='color:#a8bdd0;'>Blockchain</td>"
                        "<td style='font-family:monospace;'>"
                        "data/blocks and data/chainstate"
                        "</td>"
                        "</tr>"
                        "<tr>"
                        "<td style='color:#a8bdd0;'>Configuration</td>"
                        "<td style='font-family:monospace;'>"
                        "data/coolcoin.conf"
                        "</td>"
                        "</tr>"
                        "<tr>"
                        "<td style='color:#a8bdd0;'>Wallet</td>"
                        "<td style='font-family:monospace;'>"
                        "data/wallets/coolwallet"
                        "</td>"
                        "</tr>"
                        "<tr>"
                        "<td style='color:#a8bdd0;'>Log</td>"
                        "<td style='font-family:monospace;'>"
                        "data/debug.log"
                        "</td>"
                        "</tr>"
                        "</table>"

                        "<h2 style='color:#A78BFA;'>Troubleshooting</h2>"
                        "<p><b>Wallet says Offline:</b></p>"
                        "<ul>"
                        "<li>Verify coolcoind is running.</li>"
                        "<li>Check that RPC port 6463 is listening.</li>"
                        "<li>Open Settings and confirm the data folder.</li>"
                        "<li>Review data/debug.log for errors.</li>"
                        "</ul>"

                        "<p><b>Wallet balance is missing:</b></p>"
                        "<ul>"
                        "<li>Confirm the coolwallet wallet is loaded.</li>"
                        "<li>Wait for blockchain synchronization.</li>"
                        "<li>Refresh the dashboard.</li>"
                        "</ul>"

                        "<p><b>No peers are connected:</b></p>"
                        "<ul>"
                        "<li>Verify network port 6464 is not blocked.</li>"
                        "<li>Confirm addnode entries in coolcoin.conf.</li>"
                        "<li>Check that other Cool Coin nodes are online.</li>"
                        "</ul>"

                        "<p><b>Mining shows no hashrate:</b></p>"
                        "<ul>"
                        "<li>Confirm ckpool is listening on port 3334.</li>"
                        "<li>Confirm minerd is running.</li>"
                        "<li>Check the mining logs for RPC or Stratum errors.</li>"
                        "</ul>"

                        "<hr style='"
                        "border:0;"
                        "border-top:1px solid #27445d;"
                        "margin:18px 0;"
                        "'>"

                        "<div style='text-align:center;'>"
                        "<span style='color:#A78BFA;font-weight:bold;'>"
                        "Cool-Coin.org"
                        "</span><br>"
                        "<span style='color:#70889d;font-size:11px;'>"
                        "Cool vibes and lucky times."
                        "</span>"
                        "</div>"

                        "</body>"
                        "</html>"
                    );

                helpBrowser->setHtml(helpHtml);

                QPushButton* copySupportButton =
                    new QPushButton(
                        "Copy Support Information",
                        &dialog
                    );

                QPushButton* websiteButton =
                    new QPushButton(
                        "Open Cool-Coin.org",
                        &dialog
                    );

                QPushButton* closeButton =
                    new QPushButton(
                        "Close",
                        &dialog
                    );

                QLabel* statusLabel =
                    new QLabel(&dialog);

                statusLabel->setStyleSheet(
                    "color:#00ff66;"
                    "font-size:12px;"
                );

                QHBoxLayout* buttonLayout =
                    new QHBoxLayout();

                buttonLayout->addWidget(copySupportButton);
                buttonLayout->addWidget(websiteButton);
                buttonLayout->addStretch();
                buttonLayout->addWidget(closeButton);

                mainLayout->addWidget(titleLabel);
                mainLayout->addWidget(subtitleLabel);
                mainLayout->addWidget(helpBrowser, 1);
                mainLayout->addWidget(statusLabel);
                mainLayout->addLayout(buttonLayout);

                connect(
                    copySupportButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        statusLabel
                    ]() {
                        const QString supportText =
                            QString(
                                "CoolWallet Support Information\n"
                                "==============================\n"
                                "Version: CoolCoin v27.1.0\n"
                                "Website: Cool-Coin.org\n"
                                "RPC port: 6463\n"
                                "Network port: 6464\n"
                                "Stratum port: 3334\n"
                                "Wallet name: coolwallet\n"
                                "Application folder: %1\n"
                            ).arg(
                                QCoreApplication
                                    ::applicationDirPath()
                            );

                        QApplication
                            ::clipboard()
                            ->setText(supportText);

                        statusLabel->setText(
                            "Support information copied."
                        );
                    }
                );

                connect(
                    websiteButton,
                    &QPushButton::clicked,
                    &dialog,
                    []() {
                        QDesktopServices::openUrl(
                            QUrl(
                                "https://Cool-Coin.org"
                            )
                        );
                    }
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                dialog.exec();
            }
        );
    }

    QPushButton* aboutButton =
        findChild<QPushButton*>("aboutButton");

    if (aboutButton) {
        disconnect(
            aboutButton,
            nullptr,
            this,
            nullptr
        );

        connect(
            aboutButton,
            &QPushButton::clicked,
            this,
            [this]() {
                QDialog dialog(this);

                dialog.setWindowTitle(
                    "About CoolWallet"
                );

                dialog.resize(720, 620);
                dialog.setModal(true);

                dialog.setStyleSheet(
                    "QDialog {"
                    " background-color:#24134D;"
                    " color:#f0f7ff;"
                    "}"
                    "QLabel {"
                    " color:#f0f7ff;"
                    "}"
                    "QTextBrowser {"
                    " background-color:#1B1043;"
                    " color:#f0f7ff;"
                    " border:2px solid #A78BFA;"
                    " border-radius:10px;"
                    " padding:14px;"
                    " selection-background-color:#A78BFA;"
                    " selection-color:#24134D;"
                    "}"
                    "QPushButton {"
                    " min-height:38px;"
                    " padding:5px 15px;"
                    " color:#f0f7ff;"
                    " background-color:#555565;"
                    " border:2px solid #A78BFA;"
                    " border-radius:8px;"
                    " font-weight:700;"
                    "}"
                    "QPushButton:hover {"
                    " background-color:#777789;"
                    "}"
                    "QPushButton:pressed {"
                    " background-color:#A78BFA;"
                    " color:#24134D;"
                    "}"
                );

                QVBoxLayout* mainLayout =
                    new QVBoxLayout(&dialog);

                mainLayout->setContentsMargins(
                    18,
                    18,
                    18,
                    18
                );

                mainLayout->setSpacing(12);

                QLabel* titleLabel =
                    new QLabel(
                        "❄  COOLWALLET",
                        &dialog
                    );

                titleLabel->setAlignment(
                    Qt::AlignCenter
                );

                titleLabel->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:30px;"
                    "font-weight:900;"
                    "padding:8px;"
                );

                QLabel* versionLabel =
                    new QLabel(
                        "CoolWallet v27.3.3-dev",
                        &dialog
                    );

                versionLabel->setAlignment(
                    Qt::AlignCenter
                );

                versionLabel->setStyleSheet(
                    "color:#00ff66;"
                    "font-size:15px;"
                    "font-weight:700;"
                );

                QTextBrowser* aboutBrowser =
                    new QTextBrowser(&dialog);

                aboutBrowser->setOpenExternalLinks(true);

                aboutBrowser->setTextInteractionFlags(
                    Qt::TextSelectableByMouse |
                    Qt::LinksAccessibleByMouse
                );

                const QString aboutHtml =
                    QString(
                        "<html>"
                        "<body style='"
                        "background:#1B1043;"
                        "color:#f0f7ff;"
                        "font-family:sans-serif;"
                        "font-size:13px;"
                        "'>"

                        "<div style='"
                        "text-align:center;"
                        "font-size:15px;"
                        "line-height:1.5;"
                        "margin-bottom:16px;"
                        "'>"
                        "Cool Coin is a SHA-256 cryptocurrency designed for hybrid PoW/PoS consensus. PoS activation is planned at block 50,000. Cool Coin is a "
                        "cryptocurrency running on the Cool Chain."
                        "</div>"

                        "<table width='100%' cellpadding='7' style='"
                        "background:#0d2031;"
                        "border-collapse:collapse;"
                        "'>"

                        "<tr>"
                        "<td width='210' style='color:#a8bdd0;'>"
                        "Currency name</td>"
                        "<td style='color:#A78BFA;font-weight:bold;'>"
                        "Cool Coin</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Currency symbol</td>"
                        "<td style='color:#A78BFA;font-weight:bold;'>"
                        "COOL</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Blockchain</td>"
                        "<td>Cool Chain</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Consensus</td>"
                        "<td>Hybrid SHA-256 PoW + PoS (Planned)</td></tr><tr><td>PoS Activation</td><td>Block 50,000</td></tr><tr><td>Minimum Stake</td><td>1,000 COOL</td></tr><tr><td>Maximum Effective Stake</td><td>250,000 COOL</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Maximum supply</td>"
                        "<td style='color:#00ff66;font-weight:bold;'>"
                        "64,000,000 COOL</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Initial block reward</td>"
                        "<td>64.00000000 COOL</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Halving interval</td>"
                        "<td>500,000 blocks</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>RPC port</td>"
                        "<td>6463</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Network port</td>"
                        "<td>6464</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Mining protocol</td>"
                        "<td>Stratum on port 3334</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Wallet name</td>"
                        "<td>coolwallet</td>"
                        "</tr>"

                        "<tr>"
                        "<td style='color:#a8bdd0;'>Platform</td>"
                        "<td>Linux x86_64</td>"
                        "</tr>"

                        "</table>"

                        "<div style='"
                        "background:#092317;"
                        "border:1px solid #00cc55;"
                        "border-radius:8px;"
                        "padding:12px;"
                        "margin-top:16px;"
                        "text-align:center;"
                        "'>"
                        "<span style='"
                        "color:#00ff66;"
                        "font-weight:bold;"
                        "font-size:15px;"
                        "'>"
                        "100% Portable CoolWallet"
                        "</span><br><br>"
                        "Includes the Cool Coin node, command-line client, "
                        "blockchain files, wallet support, ckpool and "
                        "SHA-256d CPU mining tools."
                        "</div>"

                        "<div style='"
                        "text-align:center;"
                        "margin-top:18px;"
                        "'>"
                        "<span style='"
                        "color:#A78BFA;"
                        "font-weight:bold;"
                        "font-size:15px;"
                        "'>"
                        "Cool-Coin.org"
                        "</span>"
                        "</div>"

                        "<div style='"
                        "text-align:center;"
                        "color:#a8bdd0;"
                        "margin-top:14px;"
                        "'>"
                        "Copyright © 2009-2026<br>"
                        "The Cool-Coin developers"
                        "</div>"

                        "<div style='"
                        "text-align:center;"
                        "color:#70889d;"
                        "font-style:italic;"
                        "margin-top:14px;"
                        "'>"
                        "Cool vibes and lucky times."
                        "</div>"

                        "</body>"
                        "</html>"
                    );

                aboutBrowser->setHtml(aboutHtml);

                QLabel* buildLocationLabel =
                    new QLabel(
                        QString(
                            "Running from: %1"
                        ).arg(
                            QCoreApplication
                                ::applicationDirPath()
                        ),
                        &dialog
                    );

                buildLocationLabel->setWordWrap(true);
                buildLocationLabel->setTextInteractionFlags(
                    Qt::TextSelectableByMouse
                );

                buildLocationLabel->setStyleSheet(
                    "color:#70889d;"
                    "font-family:monospace;"
                    "font-size:10px;"
                );

                QPushButton* websiteButton =
                    new QPushButton(
                        "Open Cool-Coin.org",
                        &dialog
                    );

                QPushButton* copyDetailsButton =
                    new QPushButton(
                        "Copy Project Details",
                        &dialog
                    );

                QPushButton* closeButton =
                    new QPushButton(
                        "Close",
                        &dialog
                    );

                QLabel* statusLabel =
                    new QLabel(&dialog);

                statusLabel->setStyleSheet(
                    "color:#00ff66;"
                    "font-size:12px;"
                );

                QHBoxLayout* buttonLayout =
                    new QHBoxLayout();

                buttonLayout->addWidget(websiteButton);
                buttonLayout->addWidget(copyDetailsButton);
                buttonLayout->addStretch();
                buttonLayout->addWidget(closeButton);

                mainLayout->addWidget(titleLabel);
                mainLayout->addWidget(versionLabel);
                mainLayout->addWidget(aboutBrowser, 1);
                mainLayout->addWidget(buildLocationLabel);
                mainLayout->addWidget(statusLabel);
                mainLayout->addLayout(buttonLayout);

                connect(
                    websiteButton,
                    &QPushButton::clicked,
                    &dialog,
                    []() {
                        QDesktopServices::openUrl(
                            QUrl(
                                "https://Cool-Coin.org"
                            )
                        );
                    }
                );

                connect(
                    copyDetailsButton,
                    &QPushButton::clicked,
                    &dialog,
                    [
                        statusLabel
                    ]() {
                        const QString details =
                            QString(
                                "CoolWallet\n"
                                "CoolWallet v27.3.3-dev\n"
                                "Currency: Cool Coin (COOL)\n"
                                "Blockchain: Cool Chain\n"
                                "Consensus: Hybrid SHA-256 PoW + PoS (Planned)\nPoS Activation: Block 50,000\nMinimum Stake: 1,000 COOL\nMaximum Effective Stake: 250,000 COOL\n"
                                "Maximum supply: 64,000,000 COOL\n"
                                "Initial block reward: 64.00000000 COOL\n"
                                "Halving interval: 500,000 blocks\n"
                                "RPC port: 6463\n"
                                "Network port: 6464\n"
                                "Stratum port: 3334\n"
                                "Website: Cool-Coin.org\n"
                                "Copyright (C) 2009-2026 "
                                "The Cool-Coin developers\n"
                                "Application folder: %1\n"
                            ).arg(
                                QCoreApplication
                                    ::applicationDirPath()
                            );

                        QApplication
                            ::clipboard()
                            ->setText(details);

                        statusLabel->setText(
                            "Project details copied."
                        );
                    }
                );

                connect(
                    closeButton,
                    &QPushButton::clicked,
                    &dialog,
                    &QDialog::accept
                );

                dialog.exec();
            }
        );
    }

    auto refreshDashboard = [this]() {
        const QString blockchainJson =
            runCoolCoinCli({"getblockchaininfo"});

        if (!blockchainJson.isEmpty()) {
            const QJsonObject object =
                QJsonDocument::fromJson(
                    blockchainJson.toUtf8()
                ).object();

            /*
             * Display the current best block hash beneath LATEST BLOCK.
             * The label shows a readable shortened hash while its tooltip
             * contains the complete 64-character block hash.
             */
            const QString latestBlockHash =
                object.value("bestblockhash").toString().trimmed();

            if (!latestBlockHash.isEmpty()) {
                QString displayedBlockHash = latestBlockHash;

                if (latestBlockHash.length() > 32) {
                    displayedBlockHash =
                        latestBlockHash.left(16) +
                        "..." +
                        latestBlockHash.right(16);
                }

                setLabelText(
                    "latestHashValue",
                    displayedBlockHash
                );

                if (
                    QLabel* latestHashLabel =
                        findChild<QLabel*>("latestHashValue")
                ) {
                    latestHashLabel->setToolTip(latestBlockHash);
                    latestHashLabel->setTextInteractionFlags(
                        Qt::TextSelectableByMouse
                    );
                    latestHashLabel->setAlignment(Qt::AlignCenter);
                    latestHashLabel->setStyleSheet(
                        "color:#44ccff;"
                        "font-family:monospace;"
                        "font-size:11pt;"
                        "font-weight:bold;"
                        "padding:4px;"
                    );
                }
            } else {
                setLabelText(
                    "latestHashValue",
                    "Waiting for block data..."
                );
            }

            /*
             * Read the current best block header so the LATEST BLOCK card
             * displays the real block timestamp and continuously updated age.
             */
            const QString dashboardBestBlockHash =
                object.value("bestblockhash").toString().trimmed();

            if (!dashboardBestBlockHash.isEmpty()) {
                const QString blockHeaderJson =
                    runCoolCoinCli(
                        {
                            "getblockheader",
                            dashboardBestBlockHash,
                            "true"
                        }
                    );

                const QJsonDocument blockHeaderDocument =
                    QJsonDocument::fromJson(
                        blockHeaderJson.toUtf8()
                    );

                if (
                    blockHeaderDocument.isObject() &&
                    blockHeaderDocument.object().contains("time")
                ) {
                    const QJsonObject blockHeaderObject =
                        blockHeaderDocument.object();

                    const qint64 blockTimestamp =
                        blockHeaderObject
                            .value("time")
                            .toVariant()
                            .toLongLong();

                    /*
                     * Display the number of transactions contained in the
                     * current best block. This includes the coinbase reward
                     * transaction.
                     */
                    const qint64 latestBlockTransactionCount =
                        blockHeaderObject
                            .value("nTx")
                            .toVariant()
                            .toLongLong();

                    setLabelText(
                        "latestTxValue",
                        QString::number(
                            latestBlockTransactionCount
                        )
                    );

                    if (
                        QLabel* latestTxLabel =
                            findChild<QLabel*>(
                                "latestTxValue"
                            )
                    ) {
                        latestTxLabel->setAlignment(
                            Qt::AlignLeft |
                            Qt::AlignVCenter
                        );

                        latestTxLabel->setStyleSheet(
                            "color:#A78BFA;"
                            "font-size:11pt;"
                            "font-weight:700;"
                        );

                        latestTxLabel->setToolTip(
                            latestBlockTransactionCount == 1
                                ? "1 transaction in the latest block"
                                : QString(
                                    "%1 transactions in the latest block"
                                ).arg(
                                    latestBlockTransactionCount
                                )
                        );
                    }

                    const QDateTime blockDateTime =
                        QDateTime::fromSecsSinceEpoch(
                            blockTimestamp
                        ).toLocalTime();

                    const qint64 ageSeconds =
                        blockDateTime.secsTo(
                            QDateTime::currentDateTime()
                        );

                    QString ageText;

                    if (ageSeconds < 0) {
                        ageText = "just now";
                    } else if (ageSeconds < 60) {
                        ageText =
                            QString("%1 sec ago")
                                .arg(ageSeconds);
                    } else if (ageSeconds < 3600) {
                        ageText =
                            QString("%1 min ago")
                                .arg(ageSeconds / 60);
                    } else if (ageSeconds < 86400) {
                        const qint64 hours =
                            ageSeconds / 3600;

                        const qint64 minutes =
                            (ageSeconds % 3600) / 60;

                        ageText =
                            QString("%1 hr %2 min ago")
                                .arg(hours)
                                .arg(minutes);
                    } else {
                        const qint64 days =
                            ageSeconds / 86400;

                        const qint64 hours =
                            (ageSeconds % 86400) / 3600;

                        ageText =
                            QString("%1 day%2 %3 hr ago")
                                .arg(days)
                                .arg(days == 1 ? "" : "s")
                                .arg(hours);
                    }

                    const QString displayedBlockTime =
                        QString("%1  (%2)")
                            .arg(
                                blockDateTime.toString(
                                    "MM/dd/yyyy hh:mm:ss AP"
                                )
                            )
                            .arg(ageText);

                    setLabelText(
                        "latestTimeValue",
                        displayedBlockTime
                    );

                    if (
                        QLabel* latestTimeLabel =
                            findChild<QLabel*>(
                                "latestTimeValue"
                            )
                    ) {
                        latestTimeLabel->setToolTip(
                            QString(
                                "Block timestamp: %1\n"
                                "Unix time: %2"
                            )
                                .arg(
                                    blockDateTime.toString(
                                        "dddd, MMMM d, yyyy "
                                        "hh:mm:ss AP"
                                    )
                                )
                                .arg(blockTimestamp)
                        );

                        latestTimeLabel->setAlignment(
                            Qt::AlignLeft |
                            Qt::AlignVCenter
                        );

                        latestTimeLabel->setStyleSheet(
                            "color:#A78BFA;"
                            "font-weight:700;"
                            "font-size:10pt;"
                        );
                    }
                } else {
                    setLabelText(
                        "latestTimeValue",
                        "Waiting for block time..."
                    );
                }
            } else {
                setLabelText(
                    "latestTimeValue",
                    "Waiting for block data..."
                );
            }

            /*
             * Update circulating supply from the live UTXO set.
             *
             * gettxoutsetinfo can be expensive, so it is only requested
             * when the chain reaches a different block height. During normal
             * five-second dashboard refreshes, the previously retrieved value
             * remains displayed.
             */
            const qint64 coolSupplyChainHeight =
                object
                    .value("blocks")
                    .toVariant()
                    .toLongLong();

            static qint64 lastCoolSupplyHeight = -1;
            static QString cachedCoolSupplyText;

            // Scanning the UTXO set on every refresh would stall the first sync.
            if (
                !object.value("initialblockdownload").toBool() &&
                (coolSupplyChainHeight != lastCoolSupplyHeight ||
                 cachedCoolSupplyText.isEmpty())
            ) {
                const QString supplyJson =
                    runCoolCoinCli(
                        {
                            "gettxoutsetinfo"
                        }
                    );

                const QJsonDocument supplyDocument =
                    QJsonDocument::fromJson(
                        supplyJson.toUtf8()
                    );

                if (supplyDocument.isObject()) {
                    const QJsonObject supplyObject =
                        supplyDocument.object();

                    if (
                        supplyObject.contains("total_amount") &&
                        supplyObject.value("total_amount").isDouble()
                    ) {
                        const double circulatingSupply =
                            supplyObject
                                .value("total_amount")
                                .toDouble();

                        const QLocale coolNumberLocale(
                            QLocale::English,
                            QLocale::UnitedStates
                        );

                        cachedCoolSupplyText =
                            coolNumberLocale.toString(
                                circulatingSupply,
                                'f',
                                8
                            ) +
                            " COOL";

                        lastCoolSupplyHeight =
                            coolSupplyChainHeight;
                    }
                }
            }

            if (!cachedCoolSupplyText.isEmpty()) {
                setLabelText(
                    "circulatingSupplyValue",
                    cachedCoolSupplyText
                );

                if (
                    QLabel* circulatingSupplyLabel =
                        findChild<QLabel*>(
                            "circulatingSupplyValue"
                        )
                ) {
                    circulatingSupplyLabel->setAlignment(
                        Qt::AlignLeft |
                        Qt::AlignVCenter
                    );

                    circulatingSupplyLabel->setStyleSheet(
                        "color:#A78BFA;"
                        "font-size:13px;"
                        "font-weight:700;"
                    );

                    circulatingSupplyLabel->setToolTip(
                        QString(
                            "Live circulating supply from the "
                            "Cool Chain UTXO set at block %1."
                        ).arg(coolSupplyChainHeight)
                    );

                    circulatingSupplyLabel
                        ->setTextInteractionFlags(
                            Qt::TextSelectableByMouse
                        );
                }
            } else {
                setLabelText(
                    "circulatingSupplyValue",
                    "Loading supply..."
                );
            }

            setLabelText(
                "totalSupplyValue",
                "64,000,000 COOL"
            );

            /*
             * Cool Coin halving schedule:
             *
             * Initial reward: 64 COOL
             * Halving interval: 500,000 blocks
             *
             * This displays how many blocks remain until the next
             * scheduled reward halving.
             */
            const qint64 currentCoolBlockHeight =
                object
                    .value("blocks")
                    .toVariant()
                    .toLongLong();

            constexpr qint64 coolHalvingInterval =
                500000;

            const qint64 nextCoolHalvingHeight =
                (
                    (
                        currentCoolBlockHeight /
                        coolHalvingInterval
                    ) + 1
                ) *
                coolHalvingInterval;

            const qint64 blocksUntilCoolHalving =
                nextCoolHalvingHeight -
                currentCoolBlockHeight;

            const QLocale halvingNumberLocale(
                QLocale::English,
                QLocale::UnitedStates
            );

            const QString nextHalvingDisplay =
                QString("%1 block%2")
                    .arg(
                        halvingNumberLocale.toString(
                            blocksUntilCoolHalving
                        )
                    )
                    .arg(
                        blocksUntilCoolHalving == 1
                            ? ""
                            : "s"
                    );

            setLabelText(
                "nextHalvingValue",
                nextHalvingDisplay
            );

            if (
                QLabel* nextHalvingLabel =
                    findChild<QLabel*>(
                        "nextHalvingValue"
                    )
            ) {
                /*
                 * Cool Coin currently targets ten-minute blocks.
                 * This estimate is informational only because actual
                 * block discovery times vary with network hashrate.
                 */
                constexpr qint64 targetBlockSeconds =
                    10 * 60;

                const qint64 estimatedSeconds =
                    blocksUntilCoolHalving *
                    targetBlockSeconds;

                const double estimatedDays =
                    static_cast<double>(
                        estimatedSeconds
                    ) /
                    86400.0;

                const double estimatedYears =
                    estimatedDays /
                    365.25;

                QString estimatedTimeText;

                if (estimatedYears >= 1.0) {
                    estimatedTimeText =
                        QString(
                            "Approximately %1 years"
                        ).arg(
                            estimatedYears,
                            0,
                            'f',
                            1
                        );
                } else {
                    estimatedTimeText =
                        QString(
                            "Approximately %1 days"
                        ).arg(
                            estimatedDays,
                            0,
                            'f',
                            1
                        );
                }

                nextHalvingLabel->setAlignment(
                    Qt::AlignLeft |
                    Qt::AlignVCenter
                );

                nextHalvingLabel->setStyleSheet(
                    "color:#A78BFA;"
                    "font-size:13px;"
                    "font-weight:700;"
                );

                nextHalvingLabel->setToolTip(
                    QString(
                        "Current block: %1\n"
                        "Next halving block: %2\n"
                        "Blocks remaining: %3\n"
                        "%4 at the ten-minute target spacing."
                    )
                        .arg(
                            halvingNumberLocale.toString(
                                currentCoolBlockHeight
                            )
                        )
                        .arg(
                            halvingNumberLocale.toString(
                                nextCoolHalvingHeight
                            )
                        )
                        .arg(
                            halvingNumberLocale.toString(
                                blocksUntilCoolHalving
                            )
                        )
                        .arg(
                            estimatedTimeText
                        )
                );

                nextHalvingLabel
                    ->setTextInteractionFlags(
                        Qt::TextSelectableByMouse
                    );
            }

            setLabelText(
                "blockHeightValue",
                QString::number(
                    currentCoolBlockHeight
                )
            );

            setLabelText(
                "difficultyValue",
                QString::number(
                    object.value("difficulty").toDouble(),
                    'e',
                    8
                )
            );

            const qint64 blocks =
                object.value("blocks").toVariant().toLongLong();

            const qint64 headers =
                object.value("headers").toVariant().toLongLong();

            const bool initialBlockDownload =
                object.value("initialblockdownload").toBool();

            const bool fullySynced =
                !initialBlockDownload &&
                (headers <= 0 || blocks >= headers);

            const double syncPercentage =
                fullySynced
                    ? 100.0
                    : (headers > 0
                        ? qBound(
                            0.0,
                            (static_cast<double>(blocks) /
                             static_cast<double>(headers)) * 100.0,
                            99.99)
                        : 0.0);

            setLabelText(
                "syncBlocks",
                QString("%1 / %2").arg(blocks).arg(headers)
            );

            setLabelText(
                "syncPercent",
                QString::number(syncPercentage, 'f', 2) + "%"
            );

            if (auto* syncBar = findChild<QProgressBar*>("progress")) {
                syncBar->setRange(0, 10000);
                syncBar->setValue(qRound(syncPercentage * 100.0));
                syncBar->setFormat("%p%");
            }

            setLabelText(
                "syncState",
                initialBlockDownload ? "Synchronizing" : "Synchronized"
            );
        } else {
            setLabelText("blockHeightValue", "Node offline");
            setLabelText("difficultyValue", "Node offline");
            setLabelText("syncBlocks", "0 / 0");
            setLabelText("syncPercent", "0.00%");
            setLabelText("syncState", "Node offline");
        }

        const QString networkJson =
            runCoolCoinCli({"getnetworkinfo"});

        if (!networkJson.isEmpty()) {
            const QJsonObject object =
                QJsonDocument::fromJson(
                    networkJson.toUtf8()
                ).object();

            const int connections =
                object.value("connections").toInt();

            const bool networkActive =
                object.value("networkactive").toBool();

            setLabelText(
                "peersValue",
                QString::number(connections)
            );

#ifndef Q_OS_LINUX
            // The Linux card reads sockets with "ss"; ask the node elsewhere.
            QStringList peers;
            const QJsonArray peerArray =
                QJsonDocument::fromJson(
                    runCoolCoinCli({"getpeerinfo"}).toUtf8()
                ).array();

            for (const QJsonValue& peer : peerArray) {
                // An empty subver means the handshake has not completed.
                if (!peer.toObject().value("subver").toString().isEmpty()) {
                    peers << QString::fromUtf8("● ") +
                        peer.toObject().value("addr").toString();
                }
            }

            const int hiddenPeers = peers.size() - 6;

            if (hiddenPeers > 0) {
                peers = peers.mid(0, 6);
                peers << QString("+%1 more").arg(hiddenPeers);
            }

            ui->connectedPeersValue->setText(
                peers.isEmpty() ? "No peers" : peers.join('\n')
            );
#endif

            setLabelText(
                "protocolValue",
                QString::number(
                    object.value("protocolversion").toInt()
                )
            );

            QLabel* statusLabel =
                findChild<QLabel*>("networkValue");

            QLabel* peerStatusLabel =
                findChild<QLabel*>("peerNetworkStatusValue");

            QString networkStatusText;

            if (!networkActive) {
                networkStatusText = "Disabled";
            } else if (connections > 0) {
                networkStatusText = "Connected";
            } else {
                networkStatusText = "Searching for peers";
            }

            if (statusLabel) {
                statusLabel->setText(networkStatusText);
                statusLabel->setStyleSheet(
                    networkActive
                        ? "color:#00ff66;font-weight:bold;"
                        : "color:#ff5555;font-weight:bold;"
                );
            }

            if (peerStatusLabel) {
                peerStatusLabel->setText(networkStatusText);
                peerStatusLabel->setStyleSheet(
                    networkActive
                        ? "color:#00ff66;font-weight:bold;"
                        : "color:#ff5555;font-weight:bold;"
                );
            }
        } else {
            setLabelText("peersValue", "0");
            setLabelText("protocolValue", "Node offline");

            QLabel* statusLabel =
                findChild<QLabel*>("networkValue");

            QLabel* peerStatusLabel =
                findChild<QLabel*>("peerNetworkStatusValue");

            if (statusLabel) {
                statusLabel->setText("Offline");
                statusLabel->setStyleSheet(
                    "color:#ff5555;font-weight:bold;"
                );
            }

            if (peerStatusLabel) {
                peerStatusLabel->setText("Offline");
                peerStatusLabel->setStyleSheet(
                    "color:#ff5555;font-weight:bold;"
                );
            }
        }


        const QString networkHashrateText =
            runCoolCoinCli({"getnetworkhashps"});

        if (!networkHashrateText.isEmpty()) {
            bool hashOk = false;
            const double hashesPerSecond =
                networkHashrateText.toDouble(&hashOk);

            if (hashOk) {
                QString formattedHashrate;

                if (hashesPerSecond >= 1000000000000.0) {
                    formattedHashrate =
                        QString::number(
                            hashesPerSecond / 1000000000000.0, 'f', 2) + " TH/s";
                } else if (hashesPerSecond >= 1000000000.0) {
                    formattedHashrate =
                        QString::number(
                            hashesPerSecond / 1000000000.0, 'f', 2) + " GH/s";
                } else if (hashesPerSecond >= 1000000.0) {
                    formattedHashrate =
                        QString::number(
                            hashesPerSecond / 1000000.0, 'f', 2) + " MH/s";
                } else if (hashesPerSecond >= 1000.0) {
                    formattedHashrate =
                        QString::number(
                            hashesPerSecond / 1000.0, 'f', 2) + " KH/s";
                } else {
                    formattedHashrate =
                        QString::number(
                            hashesPerSecond, 'f', 2) + " H/s";
                }

                setLabelText(
                    "networkHashrateValue",
                    formattedHashrate
                );
            }
        } else {
            setLabelText(
                "networkHashrateValue",
                "Node offline"
            );
        }

        const QString balancesJson =
            runCoolCoinCli({"getbalances"}, true);

        if (!balancesJson.isEmpty()) {
            const QJsonObject mine =
                QJsonDocument::fromJson(
                    balancesJson.toUtf8()
                ).object().value("mine").toObject();

            setLabelText(
                "availableValue",
                formatCoinAmount(
                    mine.value("trusted").toDouble()
                )
            );

            setLabelText(
                "pendingValue",
                formatCoinAmount(
                    mine.value("untrusted_pending").toDouble()
                )
            );

            setLabelText(
                "immatureValue",
                formatCoinAmount(
                    mine.value("immature").toDouble()
                )
            );

            double total =
                mine.value("trusted").toDouble() +
                mine.value("untrusted_pending").toDouble() +
                mine.value("immature").toDouble();

            setLabelText(
                "totalValue",
                formatCoinAmount(total)
            );

            QLabel* totalLabel =
                findChild<QLabel*>("totalValue");

            if (totalLabel) {
                totalLabel->setStyleSheet(
                    "color:#00ff66;"
                    "font-size:18pt;"
                    "font-weight:bold;"
                );
            }
        } else {
            setLabelText("availableValue", "Wallet offline");
            setLabelText("pendingValue", "Wallet offline");
            setLabelText("immatureValue", "Wallet offline");
        }

        const QString transactionsJson =
            runCoolCoinCli(
                {
                    "listtransactions",
                    "*",
                    "10",
                    "0",
                    "true"
                },
                true
            );

        QLabel* transactionsLabel =
            findChild<QLabel*>("transactionsValue");

        if (transactionsLabel) {
            transactionsLabel->setWordWrap(true);
            transactionsLabel->setTextFormat(Qt::RichText);
            transactionsLabel->setAlignment(
                Qt::AlignTop | Qt::AlignLeft
            );

            if (!transactionsJson.isEmpty()) {
                const QJsonArray transactions =
                    QJsonDocument::fromJson(
                        transactionsJson.toUtf8()
                    ).array();

                transactionsLabel->setText(
                    transactionHtml(transactions)
                );
            } else {
                transactionsLabel->setText(
                    "<span style='color:#ff7777;'>"
                    "Wallet offline or no transaction data."
                    "</span>"
                );
            }
        }
    };

    QTimer* timer = new QTimer(this);

    connect(
        timer,
        &QTimer::timeout,
        refreshDashboard
    );

    timer->start(5000);
    refreshDashboard();
}


void MainWindow::setLabelText(
    const QString &objectName,
    const QString &text)
{
    QLabel *label = findChild<QLabel*>(objectName);

    if (label) {
        label->setText(text);
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}
