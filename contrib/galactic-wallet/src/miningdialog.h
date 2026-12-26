#ifndef COOLCOIN_QT_MININGDIALOG_H
#define COOLCOIN_QT_MININGDIALOG_H

#include <QDialog>
#include <QMap>

class QLabel;
class QLineEdit;
class QProcess;
class QPushButton;
class QSpinBox;
class QTextEdit;
class QWidget;

class MiningDialog : public QDialog
{
public:
    explicit MiningDialog(QWidget* parent = nullptr);
    ~MiningDialog() override;

    bool soloMiningActive() const;
    bool poolMiningActive() const;
    double soloHashrateHps() const;
    double poolHashrateHps() const;


private:
    QString findMinerExecutable() const;
    QString findCkpoolExecutable() const;
    QString findCkpoolConfig() const;
    QString createRuntimeCkpoolConfig() const;

    bool isSoloStratumListening() const;
    bool startWalletCkpool();
    void stopWalletCkpool();

    void startSoloMining();
    void stopSoloMining();

    void startPoolMining();
    void stopPoolMining();

    void stopProcess(QProcess* process, const QString& name);
    void appendLog(const QString& text);
    void updateButtons();
    void processMinerStatistics(const QString& output, bool solo);
    void resetMinerStatistics(bool solo);

    QString payoutAddress() const;
    int miningThreads() const;

    QLineEdit* payoutEdit_{nullptr};
    QSpinBox* threadsSpin_{nullptr};

    QPushButton* startSoloButton_{nullptr};
    QPushButton* stopSoloButton_{nullptr};
    QPushButton* startPoolButton_{nullptr};
    QPushButton* stopPoolButton_{nullptr};

    QLabel* soloStatus_{nullptr};
    QLabel* soloHashrate_{nullptr};
    QLabel* soloShares_{nullptr};
    QLabel* poolHashrate_{nullptr};
    QLabel* poolShares_{nullptr};
    QLabel* poolStatus_{nullptr};
    QTextEdit* logEdit_{nullptr};

    QProcess* ckpoolProcess_{nullptr};
    QProcess* soloMinerProcess_{nullptr};
    QProcess* poolMinerProcess_{nullptr};

    QMap<int, double> poolThreadRates_;
    QMap<int, double> soloThreadRates_;
    QString soloMinerOutputBuffer_;
    QString poolMinerOutputBuffer_;

    bool ckpoolStartedByWallet_{false};
};

#endif // COOLCOIN_QT_MININGDIALOG_H
