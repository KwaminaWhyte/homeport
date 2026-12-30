import SwiftUI

/// On a game's page, after a run that ended badly: why, in a sentence, until the next good run or until it is closed.
struct LastTimeView: View {
    let game: Game
    @ObservedObject var chosen: Chosen
    @ObservedObject var ends: Ends

    var body: some View {
        if let end = ends.all[game.id], let words = end.words, !chosen.running.contains(game.id) {
            HStack(alignment: .top, spacing: 10) {
                Image(systemName: "exclamationmark.bubble.fill").foregroundStyle(Look.coral).accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 3) {
                    Text("Last time it did not end well").font(Look.label(14))
                    Text(words).font(.system(size: 13)).foregroundStyle(Look.quiet).textSelection(.enabled).fixedSize(horizontal: false, vertical: true)
                    Button("Copy details") { copy(end, words) }.buttonStyle(GlassButton(height: 32)).padding(.top, 8)
                }
                Spacer(minLength: 0)
                Button { withAnimation(Motion.quick) { ends.forget(game.id) } } label: { Image(systemName: "xmark").font(.system(size: 11, weight: .bold)).frame(width: 28, height: 28).contentShape(Rectangle()) }
                    .buttonStyle(.plain).foregroundStyle(Look.quiet).padding(-6).help("Close").accessibilityLabel("Close")
            }
            .padding(14).background(Color.white.opacity(0.06), in: RoundedRectangle(cornerRadius: 16, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 16, style: .continuous).strokeBorder(Look.edge))
            .transition(.opacity)
        }
    }

    private func copy(_ end: LastTime, _ words: String) {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString("\(game.title), \(end.began.formatted()): \(words)\n\(end.told)", forType: .string)
        chosen.say("The details are on the clipboard")
    }
}
