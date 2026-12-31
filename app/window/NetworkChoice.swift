import SwiftUI

/// Said before a game is made, and while it is: it may go online as it would on Windows, unless the player says no. The answer is one of
/// the game's settings, so it can be changed later. Making the game never goes online: see app/trial.py.
struct NetworkChoice: View {
    let game: Game, support: URL
    @ObservedObject var chosen: Chosen
    @State private var without = false
    @State private var there = false

    var body: some View {
        HStack(spacing: 12) {
            Image(systemName: without ? "wifi.slash" : "wifi").font(.system(size: 14)).frame(width: 20).foregroundStyle(Look.quiet).accessibilityHidden(true)
            VStack(alignment: .leading, spacing: 1) {
                Text("Play without the network").font(.system(size: 13))
                Text(without ? "This game will not reach the internet or other computers." : "As on Windows, a game may go online when you play it.")
                    .font(.system(size: 12)).foregroundStyle(Look.quiet).contentTransition(.opacity).fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
            Toggle("Play without the network", isOn: $without).labelsHidden().toggleStyle(.switch).controlSize(.small)
        }
        .padding(.horizontal, 14).padding(.vertical, 10).frame(maxWidth: 420)
        .background(Color.white.opacity(0.06), in: RoundedRectangle(cornerRadius: 14, style: .continuous))
        .animation(Motion.quick, value: without)
        .onAppear { without = !GameSettings.read(game.id, support).network; there = true }
        .onChange(of: without) {
            var mine = GameSettings.read(game.id, support)
            guard there, mine.network == without else { return }
            mine.network = !without
            do { try mine.write(game.id, support) } catch { chosen.problem = "This could not be saved. \(error.localizedDescription)" }
        }
    }
}
