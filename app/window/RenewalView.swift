import SwiftUI

/// On the page of a game that an earlier Homeport made, or that asked for more while it was played: what converting it again brings.
struct RenewalView: View {
    let game: Game
    @ObservedObject var chosen: Chosen
    @ObservedObject var library: Library
    @State var missing: [String] = []

    var body: some View {
        let age = library.age(game), open = chosen.running.contains(game.id)
        VStack(spacing: 0) { if (age.again || !missing.isEmpty) && !chosen.works.has(game.id) { note(age, open) } } // not a Group: an empty one never starts its task
            .task(id: "\(open) \(chosen.works.has(game.id))") {
                let (id, support) = (game.id, library.support)
                missing = await Task.detached { Missing.names(id, support) }.value
            }
    }

    private func note(_ age: Age, _ open: Bool) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(!missing.isEmpty ? "It asked for more while you played" : age == .older ? "Made with an older Homeport" : "Made earlier").font(Look.label(14))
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

    private var words: String {
        if !missing.isEmpty {
            let some = missing.prefix(3).joined(separator: ", ") + (missing.count > 3 ? " and \(missing.count - 3) more" : "")
            return "Homeport had not converted \(some), because the game only asked for \(missing.count == 1 ? "it" : "them") now. Converting the game again tries to add \(missing.count == 1 ? "it" : "them"). Saves and settings stay."
        }
        let news = library.counting.contains(game.id) ? "the fixes made since then" : "playtime, a frame rate display and the fixes made since then"
        return "It goes on playing as it is. Converting it again adds \(news), which may or may not change how it plays. Saves and settings stay, and the new app takes its place only after it was tried out."
    }
}
