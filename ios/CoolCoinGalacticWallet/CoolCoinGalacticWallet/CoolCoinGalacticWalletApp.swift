import SwiftUI

@main
struct CoolCoinGalacticWalletApp: App {
    var body: some Scene {
        WindowGroup {
            WalletDashboardView().preferredColorScheme(.dark)
        }
    }
}
