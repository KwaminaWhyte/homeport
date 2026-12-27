import SwiftUI

/// Three short steps, the first time.
struct Welcome: View {
    @ObservedObject var chosen: Chosen
    @State private var step = 0

    var body: some View {
        let free = chosen.games.first { $0.id == "skifree" && $0.download != nil } ?? chosen.games.first { $0.download != nil }
        ZStack {
            Rectangle().fill(.ultraThinMaterial).overlay(Look.ink.opacity(0.62)).ignoresSafeArea()
            VStack(spacing: 0) {
                Porthole(size: 210, done: Double(step + 1) / 3, mood: [.calm, .eager, .glad][step])
                Group {
                    switch step {
                    case 0: words("Old Windows games, on this Mac", "Homeport turns a game you own into a real Mac app. No Windows, no emulator to set up.")
                    case 1: words("Bring your own copy", "Drop its folder, .zip or .exe anywhere in the window. It stays on your Mac, and Homeport never changes it.")
                    default: words("Try one now", free.map { "\($0.title) is free. It is \($0.download!.size) and takes a few seconds." } ?? "Add a game whenever you like.")
                    }
                }
                .id(step).transition(Motion.still ? .opacity : .asymmetric(insertion: .move(edge: .trailing).combined(with: .opacity), removal: .move(edge: .leading).combined(with: .opacity)))
                HStack(spacing: 12) {
                    if step < 2 {
                        Button("Continue") { withAnimation(Motion.settle) { step += 1 } }.buttonStyle(MainButton()).keyboardShortcut(.defaultAction)
                    } else {
                        if let free { Button("Get \(free.title)") { chosen.welcomed(); chosen.download(free) }.buttonStyle(MainButton()).keyboardShortcut(.defaultAction) }
                        Button("Look around first") { chosen.welcomed() }.buttonStyle(GlassButton())
                    }
                }
                .padding(.top, 30)
                Button("Skip") { chosen.welcomed() }.buttonStyle(.plain).font(.system(size: 13)).foregroundStyle(Look.quiet).keyboardShortcut(.cancelAction).opacity(step < 2 ? 1 : 0).padding(.top, 18)
            }
            .frame(width: 520)
        }
        .accessibilityAddTraits(.isModal)
    }

    private func words(_ title: String, _ more: String) -> some View {
        VStack(spacing: 10) {
            Text(title).font(Look.title(30)).accessibilityAddTraits(.isHeader)
            Text(more).font(.system(size: 16)).lineSpacing(3).foregroundStyle(Look.quiet).frame(height: 46, alignment: .top)
        }
        .multilineTextAlignment(.center).fixedSize(horizontal: false, vertical: true).padding(.top, 34)
    }
}
