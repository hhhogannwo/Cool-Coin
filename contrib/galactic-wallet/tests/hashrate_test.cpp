#include <QApplication>
#include <QDialog>
#include <QMap>
#include <QLabel>
#include <iostream>
#define private public
#include "miningdialog.h"
#undef private
int main(int argc, char** argv) {
    QApplication app(argc,argv);
    MiningDialog dlg;
    auto expect = [](bool ok, const char* name) {
        std::cout << (ok ? "PASS: " : "FAIL: ") << name << std::endl;
        if (!ok) std::exit(1);
    };
    dlg.processMinerStatistics("thread 0: 500 hashes, 2500 khash/s\n", true);
    expect(dlg.soloHashrate_->text().contains("2.500 MH/s"), "solo rate before first accepted share");
    dlg.processMinerStatistics("thread 1: 500 hashes, 1.", true);
    dlg.processMinerStatistics("5 Mhash/s\n", true);
    expect(dlg.soloHashrate_->text().contains("4.000 MH/s"), "fragmented line and thread total");
    dlg.processMinerStatistics("thread 0: 500 hashes, 1000 khash/s\n", false);
    expect(dlg.poolHashrate_->text().contains("1.000 MH/s"), "separate pool rate");
    expect(dlg.soloHashrate_->text().contains("4.000 MH/s"), "pool rate cannot overwrite solo");
    dlg.processMinerStatistics("accepted: 1/2 (50%), 4200 khash/s\n",true);
    expect(dlg.soloShares_->text().contains("1 / 2"), "accepted shares");
    expect(dlg.soloHashrate_->text().contains("4.200 MH/s"), "aggregate summary rate");
    dlg.resetMinerStatistics(true);
    dlg.processMinerStatistics("thread 1: 500 hashes, 250 khash/s\n",true);
    expect(dlg.soloHashrate_->text().contains("0.250 MH/s"), "reset removes stale thread rate");
    return 0;
}
