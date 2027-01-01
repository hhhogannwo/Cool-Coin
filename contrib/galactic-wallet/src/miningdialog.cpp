#include "miningdialog.h"
#include <QRegularExpression>

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QTextEdit>
#include <QThread>
#include <QVBoxLayout>

namespace {

constexpr quint16 SOLO_STRATUM_PORT = 3334;

const QString SOLO_ENDPOINT =
    QStringLiteral("stratum+tcp://127.0.0.1:3334");

const QString POOL_ENDPOINT =
    QStringLiteral("stratum+tcp://pool.cool-coin.us.com:3333");

QString firstExecutable(const QStringList& candidates)
{
    for (const QString& path : candidates) {
        QFileInfo info(path);

        if (info.exists() &&
            info.isFile() &&
            info.isExecutable()) {
            return info.absoluteFilePath();
        }
    }

    return {};
}

QString firstFile(const QStringList& candidates)
{
    for (const QString& path : candidates) {
        QFileInfo info(path);

        if (info.exists() && info.isFile()) {
            return info.absoluteFilePath();
        }
    }

    return {};
}

} // namespace


void MiningDialog::processMinerStatistics(const QString& output, bool solo)
{
    QLabel* hashrate = solo ? soloHashrate_ : poolHashrate_;
    QLabel* shares = solo ? soloShares_ : poolShares_;


    QString& buffered = solo ? soloMinerOutputBuffer_ : poolMinerOutputBuffer_;
    QMap<int, double>& threadRates = solo ? soloThreadRates_ : poolThreadRates_;
    buffered += output;
    buffered.replace(QChar('\r'), QChar('\n'));
    const int lastNewline = buffered.lastIndexOf(QChar('\n'));
    if (lastNewline < 0) {
        if (buffered.size() > 65536) buffered.clear();
        return;
    }
    const QString complete = buffered.left(lastNewline + 1);
    buffered.remove(0, lastNewline + 1);

    {
        static const QRegularExpression threadRate(
            QStringLiteral(
                R"(thread\s+(\d+):\s*\d+\s+hashes,\s*([\d.]+)\s*([kMGT]?)hash/s)"
            ),
            QRegularExpression::CaseInsensitiveOption
        );

        auto rates = threadRate.globalMatch(complete);
        bool updated = false;

        while (rates.hasNext()) {
            const auto match = rates.next();

            double speed = match.captured(2).toDouble();
            const QString unit = match.captured(3).toLower();

            if (unit == "k") speed /= 1000.0;
            else if (unit == "g") speed *= 1000.0;
            else if (unit == "t") speed *= 1000000.0;
            else if (unit.isEmpty()) speed /= 1000000.0;

            threadRates[match.captured(1).toInt()] = speed;
            updated = true;
        }

        if (updated) {
            double total = 0.0;

            for (double rate : threadRates)
                total += rate;

            hashrate->setText(
                QStringLiteral("Hashrate: %1 MH/s")
                    .arg(total, 0, 'f', 3)
            );
        }
    }

    // CPUminer summary:
    // accepted: 18777/29055 (64.63%), 20578 khash/s
    static const QRegularExpression summary(
        QStringLiteral(
            R"(accepted:\s*(\d+)\s*/\s*(\d+).*?([\d.]+)\s*([kMGT]?)hash/s)"
        ),
        QRegularExpression::CaseInsensitiveOption
    );

    QRegularExpressionMatchIterator matches =
        summary.globalMatch(complete);

    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();

        const QString accepted = match.captured(1);
        const QString submitted = match.captured(2);
        const double speed = match.captured(3).toDouble();
        const QString unit = match.captured(4).toLower();

        double mh = speed;

        if (unit == QStringLiteral("k")) mh /= 1000.0;
        else if (unit == QStringLiteral("g")) mh *= 1000.0;
        else if (unit == QStringLiteral("t")) mh *= 1000000.0;
        else if (unit.isEmpty()) mh /= 1000000.0;

        hashrate->setText(
            QStringLiteral("Hashrate: %1 MH/s")
                .arg(mh, 0, 'f', 3)
        );

        shares->setText(
            QStringLiteral("Accepted shares: %1 / %2")
                .arg(accepted, submitted)
        );
    }
}

void MiningDialog::resetMinerStatistics(bool solo)
{
    QLabel* hashrate = solo ? soloHashrate_ : poolHashrate_;
    QLabel* shares = solo ? soloShares_ : poolShares_;

    (solo ? soloThreadRates_ : poolThreadRates_).clear();
    (solo ? soloMinerOutputBuffer_ : poolMinerOutputBuffer_).clear();
    hashrate->setText(QStringLiteral("Hashrate: 0 H/s"));
    shares->setText(QStringLiteral("Accepted shares: 0"));
}

MiningDialog::MiningDialog(QWidget* parent)
    : QDialog(parent),
      ckpoolProcess_(new QProcess(this)),
      soloMinerProcess_(new QProcess(this)),
      poolMinerProcess_(new QProcess(this))
{
    setWindowTitle(tr("CoolCoin Mining"));
    setStyleSheet(R"QSS(
        QDialog {
            background-color: #24134D;
            color: #FFFFFF;
        }
        QLabel {
            color: #FFFFFF;
            background: transparent;
        }
        QGroupBox {
            background-color: #1B1043;
            color: #FFFFFF;
            border: 2px solid #8B5CF6;
            border-radius: 10px;
            margin-top: 12px;
            padding: 12px 8px 8px 8px;
            font-weight: bold;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 12px;
            padding: 0 6px;
            color: #FFFFFF;
        }
        QPushButton {
            background-color: #555565;
            color: #FFFFFF;
            border: 2px solid #A78BFA;
            border-radius: 8px;
            padding: 7px 12px;
            font-weight: bold;
        }
        QPushButton:hover {
            background-color: #777789;
        }
        QPushButton:pressed {
            background-color: #8B5CF6;
        }
        QPushButton:disabled {
            background-color: #393947;
            color: #B8B8C8;
            border-color: #666676;
        }
        QLineEdit, QSpinBox {
            background-color: #302453;
            color: #FFFFFF;
            border: 1px solid #A78BFA;
            border-radius: 5px;
            padding: 5px;
        }
        QTextEdit {
            background-color: #353542;
            color: #FFFFFF;
            border: 2px solid #8B5CF6;
            border-radius: 8px;
            padding: 8px;
        }
    )QSS");

    setMinimumSize(620, 650);

    auto* mainLayout = new QVBoxLayout(this);

    auto* title = new QLabel(tr("CoolCoin Mining"), this);

    QFont titleFont = title->font();
    titleFont.setPointSize(titleFont.pointSize() + 4);
    titleFont.setBold(true);
    title->setFont(titleFont);

    auto* description = new QLabel(
        tr("Choose Solo Mining or Pool Mining. "
           "Each mode is controlled independently."),
        this);

    description->setWordWrap(true);

    mainLayout->addWidget(title);
    mainLayout->addWidget(description);

    /*
     * Common mining settings
     */
    auto* settingsGroup =
        new QGroupBox(tr("Mining Settings"), this);

    auto* settingsLayout =
        new QFormLayout(settingsGroup);

    payoutEdit_ = new QLineEdit(settingsGroup);

    QSettings settings;

    payoutEdit_->setText(
        settings.value(
            QStringLiteral("coolcoin/miningPayoutAddress")
        ).toString()
    );

    payoutEdit_->setPlaceholderText(
        tr("Enter a CoolCoin receiving address")
    );

    threadsSpin_ = new QSpinBox(settingsGroup);

    const int idealThreads =
        qMax(1, QThread::idealThreadCount());

    threadsSpin_->setRange(1, 256);
    threadsSpin_->setValue(idealThreads);

    settingsLayout->addRow(
        tr("Mining payout address:"),
        payoutEdit_
    );

    auto* generateAddressButton =
        new QPushButton(tr("Generate Mining Address"), settingsGroup);

    settingsLayout->addRow(QString(), generateAddressButton);

    connect(generateAddressButton, &QPushButton::clicked,
            this, [this, generateAddressButton]() {
        const QString root = QCoreApplication::applicationDirPath();
        const QString cli = qEnvironmentVariable(
            "COOLCOIN_CLI", QDir(root).filePath("bin/coolcoin-cli"));
        const QString data = qEnvironmentVariable(
            "COOLCOIN_DATADIR", QDir(root).filePath("data"));
        const QString conf = qEnvironmentVariable(
            "COOLCOIN_CONF", QDir(data).filePath("coolcoin.conf"));
        const QString wallet = qEnvironmentVariable(
            "COOLCOIN_WALLET", "coolwallet");

        QProcess process;
        generateAddressButton->setEnabled(false);

        process.start(cli, {
            QString("-datadir=%1").arg(data),
            QString("-conf=%1").arg(conf),
            QString("-rpcwallet=%1").arg(wallet),
            QStringLiteral("getnewaddress"),
            QStringLiteral("mining")
        });

        bool success = process.waitForStarted(3000);
        if (success) {
            success = process.waitForFinished(15000);
        }

        if (!success && process.state() != QProcess::NotRunning) {
            process.kill();
            process.waitForFinished();
        }

        const QString address =
            QString::fromUtf8(process.readAllStandardOutput()).trimmed();

        if (success &&
            process.exitStatus() == QProcess::NormalExit &&
            process.exitCode() == 0 &&
            !address.isEmpty()) {
            payoutEdit_->setText(address);
            QSettings settings;
            settings.setValue(
                QStringLiteral("coolcoin/miningPayoutAddress"), address);
            appendLog(tr("Generated mining payout address: %1").arg(address));
        } else {
            QMessageBox::warning(
                this, tr("Mining Address"),
                tr("Could not generate an address from wallet '%1'.\n\n%2")
                    .arg(wallet,
                         QString::fromUtf8(process.readAllStandardError())));
        }

        generateAddressButton->setEnabled(true);
    });

    settingsLayout->addRow(
        tr("CPU threads:"),
        threadsSpin_
    );

    mainLayout->addWidget(settingsGroup);

    /*
     * SOLO MINING
     */
    auto* soloGroup =
        new QGroupBox(tr("Solo Mining"), this);

    auto* soloLayout =
        new QVBoxLayout(soloGroup);

    auto* soloInfo = new QLabel(
        tr("Local CKPool Stratum\n"
           "127.0.0.1:3334\n\n"
           "Solo mode starts the wallet-packaged CKPool "
           "when one is not already listening, then starts "
           "minerd against the local Stratum server."),
        soloGroup);

    soloInfo->setWordWrap(true);

    soloStatus_ =
        new QLabel(tr("Status: Stopped"), soloGroup);

    auto* soloButtons =
        new QHBoxLayout();

    startSoloButton_ =
        new QPushButton(tr("Start Solo Mining"), soloGroup);

    stopSoloButton_ =
        new QPushButton(tr("Stop Solo Mining"), soloGroup);

    startSoloButton_->setMinimumHeight(42);
    stopSoloButton_->setMinimumHeight(42);

    soloButtons->addWidget(startSoloButton_);
    soloButtons->addWidget(stopSoloButton_);

#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    soloInfo->setText(tr("Solo mining requires a compatible external CKPool server at 127.0.0.1:3334. Native CKPool is not included."));
#endif
    soloLayout->addWidget(soloInfo);
    soloLayout->addWidget(soloStatus_);
    soloHashrate_ = new QLabel(tr("Hashrate: 0 H/s"), soloGroup);
    soloShares_ = new QLabel(tr("Accepted shares: 0"), soloGroup);
    soloLayout->addWidget(soloHashrate_);
    soloLayout->addWidget(soloShares_);
    soloLayout->addLayout(soloButtons);

    mainLayout->addWidget(soloGroup);

    /*
     * POOL MINING
     */
    auto* poolGroup =
        new QGroupBox(tr("Pool Mining"), this);

    auto* poolLayout =
        new QVBoxLayout(poolGroup);

    auto* poolInfo = new QLabel(
        tr("Public CoolCoin Pool\n"
           "pool.cool-coin.us.com:3333\n\n"
           "Pool mode starts minerd directly against "
           "the public pool. Local CKPool is not started."),
        poolGroup);

    poolInfo->setWordWrap(true);

    poolStatus_ =
        new QLabel(tr("Status: Stopped"), poolGroup);

    auto* poolButtons =
        new QHBoxLayout();

    startPoolButton_ =
        new QPushButton(tr("Start Pool Mining"), poolGroup);

    stopPoolButton_ =
        new QPushButton(tr("Stop Pool Mining"), poolGroup);

    startPoolButton_->setMinimumHeight(42);
    stopPoolButton_->setMinimumHeight(42);

    poolButtons->addWidget(startPoolButton_);
    poolButtons->addWidget(stopPoolButton_);

    poolLayout->addWidget(poolInfo);
    poolLayout->addWidget(poolStatus_);
    poolHashrate_ = new QLabel(tr("Hashrate: 0 H/s"), poolGroup);
    poolShares_ = new QLabel(tr("Accepted shares: 0"), poolGroup);
    poolLayout->addWidget(poolHashrate_);
    poolLayout->addWidget(poolShares_);
    poolLayout->addLayout(poolButtons);

    mainLayout->addWidget(poolGroup);

    /*
     * Mining log
     */
    logEdit_ = new QTextEdit(this);
    logEdit_->setReadOnly(true);
    logEdit_->setMinimumHeight(150);

    mainLayout->addWidget(
        new QLabel(tr("Mining Log"), this)
    );

    mainLayout->addWidget(logEdit_);

    ckpoolProcess_->setProcessChannelMode(
        QProcess::MergedChannels
    );

    soloMinerProcess_->setProcessChannelMode(
        QProcess::MergedChannels
    );

    poolMinerProcess_->setProcessChannelMode(
        QProcess::MergedChannels
    );

    connect(
        startSoloButton_,
        &QPushButton::clicked,
        this,
        [this] {
            startSoloMining();
        }
    );

    connect(
        stopSoloButton_,
        &QPushButton::clicked,
        this,
        [this] {
            stopSoloMining();
        }
    );

    connect(
        startPoolButton_,
        &QPushButton::clicked,
        this,
        [this] {
            startPoolMining();
        }
    );

    connect(
        stopPoolButton_,
        &QPushButton::clicked,
        this,
        [this] {
            stopPoolMining();
        }
    );

    connect(
        ckpoolProcess_,
        &QProcess::readyReadStandardOutput,
        this,
        [this] {
            const QString output =
                QString::fromUtf8(
                    ckpoolProcess_->readAllStandardOutput()
                ).trimmed();

            if (!output.isEmpty()) {
                appendLog(
                    QStringLiteral("CKPOOL: %1")
                        .arg(output)
                );

                // CKPool aggregate statistics are not the local CPU miner rate.

            }
        }
    );

    connect(
        soloMinerProcess_,
        &QProcess::readyReadStandardOutput,
        this,
        [this] {
            const QString output =
                QString::fromUtf8(
                    soloMinerProcess_->readAllStandardOutput()
                );

            if (!output.isEmpty()) {
                appendLog(
                    QStringLiteral("SOLO: %1")
                        .arg(output)
                );
                processMinerStatistics(output, true);
            }
        }
    );

    connect(
        poolMinerProcess_,
        &QProcess::readyReadStandardOutput,
        this,
        [this] {
            const QString output =
                QString::fromUtf8(
                    poolMinerProcess_->readAllStandardOutput()
                );

            if (!output.isEmpty()) {
                appendLog(
                    QStringLiteral("POOL: %1")
                        .arg(output)
                );
                processMinerStatistics(output, false);
            }
        }
    );

    connect(
        soloMinerProcess_,
        qOverload<int, QProcess::ExitStatus>(
            &QProcess::finished
        ),
        this,
        [this](int exitCode, QProcess::ExitStatus) {
            appendLog(
                tr("Solo miner exited with code %1.")
                    .arg(exitCode)
            );

            soloStatus_->setText(
                tr("Status: Stopped")
            );

            updateButtons();
        }
    );

    connect(
        poolMinerProcess_,
        qOverload<int, QProcess::ExitStatus>(
            &QProcess::finished
        ),
        this,
        [this](int exitCode, QProcess::ExitStatus) {
            appendLog(
                tr("Pool miner exited with code %1.")
                    .arg(exitCode)
            );

            poolStatus_->setText(
                tr("Status: Stopped")
            );

            updateButtons();
        }
    );

    appendLog(
        tr("Ready. Solo uses 127.0.0.1:3334. "
           "Pool uses pool.cool-coin.us.com:3333.")
    );

    updateButtons();
}

MiningDialog::~MiningDialog()
{
    /*
     * Only processes represented by these QProcess objects are stopped.
     * An externally running CKPool is never killed.
     */
    stopSoloMining();
    stopPoolMining();
}

QString MiningDialog::findMinerExecutable() const
{
    const QString appDir =
        QCoreApplication::applicationDirPath();

    QStringList candidates{
#ifdef Q_OS_WIN
        appDir + QStringLiteral("/bin/minerd.exe"),
        appDir + QStringLiteral("/minerd.exe"),
#endif
        appDir + QStringLiteral("/minerd"),
        appDir + QStringLiteral("/bin/minerd"),
        appDir + QStringLiteral("/../bin/minerd"),
        appDir + QStringLiteral("/../../bin/minerd")
    };

    const QString systemMiner =
        QStandardPaths::findExecutable(
            QStringLiteral("minerd")
        );

    if (!systemMiner.isEmpty()) {
        candidates << systemMiner;
    }

    return firstExecutable(candidates);
}

QString MiningDialog::findCkpoolExecutable() const
{
    const QString appDir =
        QCoreApplication::applicationDirPath();

    QStringList candidates{
        appDir + QStringLiteral("/ckpool"),
        appDir + QStringLiteral("/bin/ckpool"),
        appDir + QStringLiteral("/../bin/ckpool"),
        appDir + QStringLiteral("/../../bin/ckpool")
    };

    const QString systemCkpool =
        QStandardPaths::findExecutable(
            QStringLiteral("ckpool")
        );

    if (!systemCkpool.isEmpty()) {
        candidates << systemCkpool;
    }

    return firstExecutable(candidates);
}

QString MiningDialog::findCkpoolConfig() const
{
    const QString appDir =
        QCoreApplication::applicationDirPath();

    return firstFile({
        appDir + QStringLiteral("/ckpool.conf"),
        appDir + QStringLiteral("/config/ckpool.conf"),
        appDir + QStringLiteral("/../config/ckpool.conf"),
        appDir + QStringLiteral("/../../config/ckpool.conf")
    });
}

QString MiningDialog::createRuntimeCkpoolConfig() const
{
    const QString overridePath =
        qEnvironmentVariable("COOLCOIN_CKPOOL_CONF");

    const QString templatePath =
        overridePath.isEmpty()
            ? findCkpoolConfig()
            : overridePath;

    if (templatePath.isEmpty()) {
        return {};
    }

    QFile input(templatePath);

    if (!input.open(QIODevice::ReadOnly)) {
        return {};
    }

    QJsonParseError error;

    const QJsonDocument document =
        QJsonDocument::fromJson(
            input.readAll(),
            &error
        );

    input.close();

    if (error.error != QJsonParseError::NoError ||
        !document.isObject()) {
        return {};
    }

    QJsonObject root = document.object();

    root.insert(
        QStringLiteral("btcaddress"),
        payoutAddress()
    );

    /*
     * Enforce the correct CoolCoin Solo Stratum endpoint,
     * regardless of what an older template contains.
     */
    root.insert(
        QStringLiteral("serverurl"),
        QJsonArray{
            QStringLiteral("127.0.0.1:3334")
        }
    );

    const QString runtimeRoot =
        QStandardPaths::writableLocation(
            QStandardPaths::AppLocalDataLocation
        ) + QStringLiteral("/mining");

    if (!QDir().mkpath(runtimeRoot)) {
        return {};
    }

    const QString runtimePath =
        runtimeRoot +
        QStringLiteral("/ckpool-runtime.conf");

    QFile output(runtimePath);

    if (!output.open(
            QIODevice::WriteOnly |
            QIODevice::Truncate)) {
        return {};
    }

    if (!output.setPermissions(
            QFileDevice::ReadOwner |
            QFileDevice::WriteOwner)) {
        output.close();
        return {};
    }

    output.write(
        QJsonDocument(root).toJson(
            QJsonDocument::Indented
        )
    );

    output.close();

    return runtimePath;
}

QString MiningDialog::payoutAddress() const
{
    return payoutEdit_->text().trimmed();
}

int MiningDialog::miningThreads() const
{
    return threadsSpin_->value();
}

void MiningDialog::appendLog(const QString& text)
{
    logEdit_->append(text);
}

bool MiningDialog::isSoloStratumListening() const
{
    QTcpSocket socket;

    socket.connectToHost(
        QHostAddress::LocalHost,
        SOLO_STRATUM_PORT
    );

    const bool connected =
        socket.waitForConnected(300);

    if (connected) {
        socket.disconnectFromHost();
    }

    return connected;
}

bool MiningDialog::startWalletCkpool()
{
    if (isSoloStratumListening()) {
        ckpoolStartedByWallet_ = false;

        appendLog(
            tr("CKPool is already listening on "
               "127.0.0.1:3334. "
               "The wallet will use it without taking ownership.")
        );

        return true;
    }

    const QString executable =
        findCkpoolExecutable();

    const QString templateConfig =
        findCkpoolConfig();

    if (executable.isEmpty()) {
        QMessageBox::warning(
            this,
            tr("CKPool Not Found"),
            tr("CoolWallet could not find the CKPool executable.\n\n"
               "The release package must contain:\n"
               "bin/ckpool")
        );

        appendLog(
            tr("ERROR: CKPool executable not found.")
        );

        return false;
    }

    if (templateConfig.isEmpty()) {
        QMessageBox::warning(
            this,
            tr("CKPool Configuration Not Found"),
            tr("CoolWallet could not find ckpool.conf.\n\n"
               "The release package must contain:\n"
               "config/ckpool.conf")
        );

        appendLog(
            tr("ERROR: ckpool.conf not found.")
        );

        return false;
    }

    const QString config =
        createRuntimeCkpoolConfig();

    if (config.isEmpty()) {
        QMessageBox::warning(
            this,
            tr("CKPool Configuration Error"),
            tr("CoolWallet could not create the runtime "
               "CKPool configuration.")
        );

        appendLog(
            tr("ERROR: Could not create runtime ckpool.conf.")
        );

        return false;
    }

    appendLog(
        tr("Starting CKPool: %1")
            .arg(executable)
    );

    appendLog(
        tr("Runtime CKPool configuration: %1")
            .arg(config)
    );

    ckpoolProcess_->setWorkingDirectory(
        QFileInfo(executable).absolutePath()
    );

    ckpoolProcess_->start(
        executable,
        {
            QStringLiteral("-k"),
            QStringLiteral("-c"),
            config
        }
    );

    if (!ckpoolProcess_->waitForStarted(5000)) {
        appendLog(
            tr("ERROR: CKPool failed to start: %1")
                .arg(ckpoolProcess_->errorString())
        );

        QMessageBox::warning(
            this,
            tr("CKPool Start Failed"),
            tr("CKPool could not be started.\n\n%1")
                .arg(ckpoolProcess_->errorString())
        );

        return false;
    }

    ckpoolStartedByWallet_ = true;

    /*
     * Wait briefly for CKPool to open Stratum 3334.
     */
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < 10000) {
        if (isSoloStratumListening()) {
            appendLog(
                tr("CKPool is ready on 127.0.0.1:3334.")
            );

            return true;
        }

        if (ckpoolProcess_->state() ==
            QProcess::NotRunning) {

            appendLog(
                tr("ERROR: CKPool exited before "
                   "opening port 3334.")
            );

            ckpoolStartedByWallet_ = false;
            return false;
        }

        QApplication::processEvents();
        QThread::msleep(100);
    }

    appendLog(
        tr("ERROR: CKPool did not open port 3334 "
           "within 10 seconds.")
    );

    stopWalletCkpool();
    return false;
}

void MiningDialog::stopWalletCkpool()
{
    if (!ckpoolStartedByWallet_) {
        return;
    }

    stopProcess(
        ckpoolProcess_,
        tr("CKPool")
    );

    ckpoolStartedByWallet_ = false;
}

void MiningDialog::stopProcess(
    QProcess* process,
    const QString& name)
{
    if (!process ||
        process->state() == QProcess::NotRunning) {
        return;
    }

    appendLog(
        tr("Stopping %1...").arg(name)
    );

    process->terminate();

    if (!process->waitForFinished(3000)) {
        appendLog(
            tr("%1 did not terminate; killing wallet-started process.")
                .arg(name)
        );

        process->kill();
        process->waitForFinished(1500);
    }
}

void MiningDialog::startSoloMining()
{
    if (soloMinerProcess_->state() !=
        QProcess::NotRunning) {
        return;
    }

    const QString address =
        payoutAddress();

    if (address.isEmpty()) {
        QMessageBox::information(
            this,
            tr("Mining Address Required"),
            tr("Enter a CoolCoin receiving address "
               "before starting Solo Mining.")
        );

        return;
    }

    const QString miner =
        findMinerExecutable();

    if (miner.isEmpty()) {
        QMessageBox::warning(
            this,
            tr("Miner Not Found"),
            tr("CoolWallet could not find minerd.\n\n"
               "The release package must contain:\n"
               "bin/minerd")
        );

        appendLog(
            tr("ERROR: minerd executable not found.")
        );

        return;
    }

    QSettings settings;
    settings.setValue(
        QStringLiteral("coolcoin/miningPayoutAddress"),
        address
    );

    soloStatus_->setText(
        tr("Status: Starting CKPool...")
    );

    if (!startWalletCkpool()) {
        soloStatus_->setText(
            tr("Status: CKPool failed")
        );

        updateButtons();
        return;
    }

    appendLog(
        tr("Starting Solo miner: %1")
            .arg(miner)
    );

    appendLog(
        tr("Solo endpoint: %1")
            .arg(SOLO_ENDPOINT)
    );

    resetMinerStatistics(true);

    soloMinerProcess_->setWorkingDirectory(
        QFileInfo(miner).absolutePath()
    );

    soloMinerProcess_->start(
        miner,
        {
            QStringLiteral("-a"),
            QStringLiteral("sha256d"),

            QStringLiteral("-o"),
            SOLO_ENDPOINT,

            QStringLiteral("-u"),
            address,

            QStringLiteral("-p"),
            QStringLiteral("x"),

            QStringLiteral("-t"),
            QString::number(miningThreads())
        }
    );

    if (!soloMinerProcess_->waitForStarted(5000)) {
        appendLog(
            tr("ERROR: Solo miner failed to start: %1")
                .arg(
                    soloMinerProcess_->errorString()
                )
        );

        soloStatus_->setText(
            tr("Status: Failed")
        );

        stopWalletCkpool();
        updateButtons();

        QMessageBox::warning(
            this,
            tr("Solo Mining Start Failed"),
            tr("minerd could not be started.\n\n%1")
                .arg(
                    soloMinerProcess_->errorString()
                )
        );

        return;
    }

    soloStatus_->setText(
        tr("Status: Running — 127.0.0.1:3334")
    );

    appendLog(
        tr("Solo Mining started.")
    );

    updateButtons();
}

void MiningDialog::stopSoloMining()
{
    stopProcess(
        soloMinerProcess_,
        tr("Solo miner")
    );

    stopWalletCkpool();
    resetMinerStatistics(true);

    if (soloStatus_) {
        soloStatus_->setText(
            tr("Status: Stopped")
        );
    }

    updateButtons();
}

void MiningDialog::startPoolMining()
{
    if (poolMinerProcess_->state() !=
        QProcess::NotRunning) {
        return;
    }

    const QString address =
        payoutAddress();

    if (address.isEmpty()) {
        QMessageBox::information(
            this,
            tr("Mining Address Required"),
            tr("Enter a CoolCoin receiving address "
               "before starting Pool Mining.")
        );

        return;
    }


    // Public pool mining requires a valid mainnet address.
    const QString root = QCoreApplication::applicationDirPath();

    const QString cli = qEnvironmentVariable(
        "COOLCOIN_CLI", QDir(root).filePath("bin/coolcoin-cli"));

    const QString data = qEnvironmentVariable(
        "COOLCOIN_DATADIR", QDir(root).filePath("data"));

    const QString conf = qEnvironmentVariable(
        "COOLCOIN_CONF", QDir(data).filePath("coolcoin.conf"));

    auto miningRpc = [&](const QStringList& args) -> QJsonObject {
        QProcess process;

        QStringList command{
            QString("-datadir=%1").arg(data),
            QString("-conf=%1").arg(conf)
        };

        command.append(args);
        process.start(cli, command);

        if (!process.waitForStarted(3000) ||
            !process.waitForFinished(10000)) {
            process.kill();
            process.waitForFinished(3000);
            return {};
        }

        if (process.exitStatus() != QProcess::NormalExit ||
            process.exitCode() != 0) {
            return {};
        }

        return QJsonDocument::fromJson(
            process.readAllStandardOutput()).object();
    };

    const QJsonObject chain = miningRpc({
        QStringLiteral("getblockchaininfo")
    });

    if (chain.value("chain").toString() != "main") {
        QMessageBox::warning(
            this, tr("Mainnet Required"),
            tr("Public pool mining requires a connected mainnet node."));
        return;
    }

    const QJsonObject validation = miningRpc({
        QStringLiteral("validateaddress"), address
    });

    if (!validation.value("isvalid").toBool(false)) {
        QMessageBox::warning(
            this, tr("Invalid Mining Address"),
            tr("Enter a valid CoolCoin mainnet receiving address."));
        return;
    }

    appendLog(tr("Mainnet mining address verified."));

    const QString miner =
        findMinerExecutable();

    if (miner.isEmpty()) {
        QMessageBox::warning(
            this,
            tr("Miner Not Found"),
            tr("CoolWallet could not find minerd.\n\n"
               "The release package must contain:\n"
               "bin/minerd")
        );

        appendLog(
            tr("ERROR: minerd executable not found.")
        );

        return;
    }

    QSettings settings;
    settings.setValue(
        QStringLiteral("coolcoin/miningPayoutAddress"),
        address
    );

    appendLog(
        tr("Starting Pool miner: %1")
            .arg(miner)
    );

    appendLog(
        tr("Pool endpoint: %1")
            .arg(POOL_ENDPOINT)
    );

    poolMinerProcess_->setWorkingDirectory(
        QFileInfo(miner).absolutePath()
    );


    poolThreadRates_.clear();
    resetMinerStatistics(false);

    poolMinerProcess_->start(
        miner,
        {
            QStringLiteral("-a"),
            QStringLiteral("sha256d"),

            QStringLiteral("-o"),
            POOL_ENDPOINT,

            QStringLiteral("-u"),
            address,

            QStringLiteral("-p"),
            QStringLiteral("x"),

            QStringLiteral("-t"),
            QString::number(miningThreads())
        }
    );

    if (!poolMinerProcess_->waitForStarted(5000)) {
        appendLog(
            tr("ERROR: Pool miner failed to start: %1")
                .arg(
                    poolMinerProcess_->errorString()
                )
        );

        poolStatus_->setText(
            tr("Status: Failed")
        );

        updateButtons();

        QMessageBox::warning(
            this,
            tr("Pool Mining Start Failed"),
            tr("minerd could not be started.\n\n%1")
                .arg(
                    poolMinerProcess_->errorString()
                )
        );

        return;
    }

    poolStatus_->setText(
        tr("Status: Running — pool.cool-coin.us.com:3333")
    );

    appendLog(
        tr("Pool Mining started.")
    );

    updateButtons();
}

void MiningDialog::stopPoolMining()
{
    stopProcess(
        poolMinerProcess_,
        tr("Pool miner")
    );

    if (poolStatus_) {
        poolStatus_->setText(
            tr("Status: Stopped")
        );
    }


    poolThreadRates_.clear();
    resetMinerStatistics(false);

    updateButtons();
}

void MiningDialog::updateButtons()
{
    if (!startSoloButton_) {
        return;
    }

    const bool soloRunning =
        soloMinerProcess_ &&
        soloMinerProcess_->state() !=
            QProcess::NotRunning;

    const bool poolRunning =
        poolMinerProcess_ &&
        poolMinerProcess_->state() !=
            QProcess::NotRunning;

    startSoloButton_->setEnabled(
        !soloRunning
    );

    stopSoloButton_->setEnabled(
        soloRunning
    );

    startPoolButton_->setEnabled(
        !poolRunning
    );

    stopPoolButton_->setEnabled(
        poolRunning
    );
}


static double readMiningHashrate(const QLabel* label)
{
    if (!label) return 0.0;

    const QRegularExpression pattern(
        QStringLiteral(R"(([0-9]+(?:\.[0-9]+)?)\s*([kKmMgGtT]?H/s))")
    );

    const auto match = pattern.match(label->text());
    if (!match.hasMatch()) return 0.0;

    double value = match.captured(1).toDouble();
    const QString unit = match.captured(2).toUpper();

    if (unit == "KH/S") value *= 1000.0;
    else if (unit == "MH/S") value *= 1000000.0;
    else if (unit == "GH/S") value *= 1000000000.0;
    else if (unit == "TH/S") value *= 1000000000000.0;

    return value;
}

bool MiningDialog::soloMiningActive() const
{
    return soloMinerProcess_->state() == QProcess::Running;
}

bool MiningDialog::poolMiningActive() const
{
    return poolMinerProcess_->state() == QProcess::Running;
}

double MiningDialog::soloHashrateHps() const
{
    return soloMiningActive() ? readMiningHashrate(soloHashrate_) : 0.0;
}

double MiningDialog::poolHashrateHps() const
{
    return poolMiningActive() ? readMiningHashrate(poolHashrate_) : 0.0;
}
