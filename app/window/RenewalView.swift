import SwiftUI

/// On the page of a game that an earlier Homeport made: that it goes on as it is, and what converting it again brings.
struct RenewalView: View {
    let game: Game
    @ObservedObject var chosen: Chosen
    @ObservedObject var library: Library

    var body: some View {
        let age = library.age(game)
        if age.again && !chosen.works.has(game.id) {
            let open = chosen.running.contains(game.id)
            VStack(alignment: .leading, spacing: 4) {
                Text(age == .older ? "Made with an older Homeport" : "Made earlier").font(Look.label(14))
                Text(words).font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
                HStack(spacing: 12) {
                    Button(chosen.renewing(game)) { chosen.renew(game) }.buttonStyle(GlassButton(height: 32)).disabled(open)
                    if open { Text("Quit the game first.").font(.system(size: 12)).foregroundStyle(Look.quiet) }
                }
                .padding(.top, 8)
            }
            .padding(14).frame(maxWidth: .infinity, alignment: .leading)
            .background(Color.white.opacity(0.06), in: RoundedRectangle(cornerRadius: 16, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 16, style: .continuous).strokeBorder(Look.edge))
            .transition(.opacity)
        }
    }

    private var words: String {
        let news = library.counting.contains(game.id) ? "the fixes made since then" : "playtime, a frame rate display and the fixes made since then"
        return "It goes on playing as it is. Converting it again adds \(news), which may or may not change how it plays. Saves and settings stay, and the new app takes its place only after it was tried out."
    }
}
