import SwiftUI

private enum CoolTheme {
    static let background = Color.black
    static let panel = Color(red: 0.035, green: 0.045, blue: 0.04)
    static let green = Color(red: 0, green: 1, blue: 0.40)
    static let muted = Color(red: 0.62, green: 0.68, blue: 0.64)
}

struct WalletDashboardView: View {
    @State private var selectedTab = 0

    var body: some View {
        ZStack {
            CoolTheme.background.ignoresSafeArea()
            Group {
                switch selectedTab {
                case 1: WalletActionView(title: "Send COOL", symbol: "arrow.up.right")
                case 2: WalletActionView(title: "Receive COOL", symbol: "arrow.down.left")
                case 3: ActivityView()
                case 4: QRScannerScreen()
                default: dashboard
                }
            }
        }
        .safeAreaInset(edge: .bottom) {
            HStack(spacing: 0) {
                tab("Overview", icon: "square.grid.2x2", index: 0)
                tab("Send", icon: "arrow.up.right", index: 1)
                tab("Receive", icon: "arrow.down.left", index: 2)
                tab("Activity", icon: "clock.arrow.circlepath", index: 3)
                tab("Scan", icon: "qrcode.viewfinder", index: 4)
            }
            .padding(.top, 10)
            .background(CoolTheme.panel)
            .overlay(alignment: .top) { Rectangle().fill(CoolTheme.green.opacity(0.55)).frame(height: 1) }
        }
        .tint(CoolTheme.green)
    }

    private var dashboard: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 18) {
                HStack(spacing: 12) {
                    Image("CoolWallet-Top-Banner")
                        .resizable()
                        .scaledToFit()
                        .frame(maxWidth: 185, maxHeight: 52)
                        .accessibilityLabel("Cool Coin wallet")
                    VStack(alignment: .leading, spacing: 3) {
                        Text("COOL COIN").font(.system(size: 19, weight: .black, design: .rounded)).tracking(1.4).foregroundStyle(.white)
                        Text("GALACTIC WALLET").font(.system(size: 10, weight: .bold)).tracking(2.2).foregroundStyle(CoolTheme.green)
                    }
                    Spacer()
                    Image(systemName: "lock.fill").foregroundStyle(CoolTheme.green)
                }
                .padding(.top, 12)

                VStack(alignment: .leading, spacing: 12) {
                    Text("WALLET BALANCE").font(.system(size: 12, weight: .bold)).tracking(1.5).foregroundStyle(CoolTheme.green)
                    Text("— COOL").font(.system(size: 34, weight: .bold, design: .rounded)).foregroundStyle(.white).minimumScaleFactor(0.7).lineLimit(1)
                    Text("USD value unavailable until price feed is connected").font(.system(size: 12)).foregroundStyle(CoolTheme.muted)
                    HStack(spacing: 10) {
                        balanceDetail("AVAILABLE", value: "—")
                        balanceDetail("PENDING", value: "—")
                        balanceDetail("IMMATURE", value: "—")
                    }
                    HStack(spacing: 12) {
                        actionButton("Send", icon: "arrow.up.right", tab: 1)
                        actionButton("Receive", icon: "arrow.down.left", tab: 2)
                    }.padding(.top, 5)
                }
                .padding(18)
                .background(CoolTheme.panel, in: RoundedRectangle(cornerRadius: 18))
                .overlay(RoundedRectangle(cornerRadius: 18).stroke(CoolTheme.green, lineWidth: 1.5))

                sectionCard("BLOCKCHAIN SYNC", icon: "arrow.triangle.2.circlepath") {
                    metricRow("Status", "Not connected")
                    metricRow("Block height", "—")
                    metricRow("Progress", "—")
                }
                sectionCard("NETWORK STATUS", icon: "network") {
                    metricRow("Peers", "—")
                    metricRow("Network", "Cool Coin")
                    metricRow("Connection", "Not configured")
                }
                sectionCard("RECENT TRANSACTIONS", icon: "clock.arrow.circlepath") {
                    Text("Transaction history will appear here after the wallet is securely connected.")
                        .font(.system(size: 13)).foregroundStyle(CoolTheme.muted)
                }
                Text("COOL COIN ONLY • No other cryptocurrencies")
                    .font(.system(size: 10, weight: .bold)).tracking(1.2)
                    .foregroundStyle(CoolTheme.green.opacity(0.8))
                    .frame(maxWidth: .infinity).padding(.vertical, 8)
            }
            .padding(.horizontal, 16)
            .padding(.bottom, 20)
        }
    }

    private func balanceDetail(_ title: String, value: String) -> some View {
        VStack(alignment: .leading, spacing: 5) {
            Text(title).font(.system(size: 9, weight: .bold)).tracking(0.7).foregroundStyle(CoolTheme.muted)
            Text(value).font(.system(size: 15, weight: .semibold, design: .rounded)).foregroundStyle(.white)
        }.frame(maxWidth: .infinity, alignment: .leading)
    }

    private func sectionCard<Content: View>(_ title: String, icon: String, @ViewBuilder content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 12) {
            Label(title, systemImage: icon).font(.system(size: 12, weight: .bold)).tracking(1).foregroundStyle(CoolTheme.green)
            content()
        }
        .padding(16).frame(maxWidth: .infinity, alignment: .leading)
        .background(CoolTheme.panel, in: RoundedRectangle(cornerRadius: 16))
        .overlay(RoundedRectangle(cornerRadius: 16).stroke(CoolTheme.green.opacity(0.55), lineWidth: 1))
    }

    private func metricRow(_ name: String, _ value: String) -> some View {
        HStack {
            Text(name).foregroundStyle(CoolTheme.muted)
            Spacer()
            Text(value).foregroundStyle(.white).fontWeight(.medium)
        }.font(.system(size: 13))
    }

    private func actionButton(_ title: String, icon: String, tab: Int) -> some View {
        Button { selectedTab = tab } label: {
            Label(title, systemImage: icon).font(.system(size: 14, weight: .bold))
                .frame(maxWidth: .infinity).padding(.vertical, 13)
                .background(CoolTheme.green, in: RoundedRectangle(cornerRadius: 10)).foregroundStyle(.black)
        }
    }

    private func tab(_ title: String, icon: String, index: Int) -> some View {
        Button { selectedTab = index } label: {
            VStack(spacing: 5) {
                Image(systemName: icon).font(.system(size: 17, weight: .semibold))
                Text(title).font(.system(size: 10, weight: .semibold))
            }
            .foregroundStyle(selectedTab == index ? CoolTheme.green : CoolTheme.muted)
            .frame(maxWidth: .infinity)
        }
    }
}

private struct WalletActionView: View {
    let title: String
    let symbol: String
    var body: some View {
        VStack(spacing: 16) {
            Image(systemName: symbol).font(.system(size: 38)).foregroundStyle(CoolTheme.green)
            Text(title).font(.system(size: 24, weight: .bold)).foregroundStyle(.white)
            Text("Wallet connection and transaction signing are not configured yet. No funds can be sent or received from this preview.")
                .multilineTextAlignment(.center).font(.system(size: 14)).foregroundStyle(CoolTheme.muted).padding(.horizontal, 28)
        }.frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}

private struct ActivityView: View {
    var body: some View {
        VStack(spacing: 14) {
            Image(systemName: "clock.arrow.circlepath").font(.system(size: 36)).foregroundStyle(CoolTheme.green)
            Text("COOL COIN ACTIVITY").font(.system(size: 20, weight: .bold)).foregroundStyle(.white)
            Text("Your confirmed and pending COOL transactions will appear here once connected.")
                .multilineTextAlignment(.center).font(.system(size: 14)).foregroundStyle(CoolTheme.muted).padding(.horizontal, 28)
        }.frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}
