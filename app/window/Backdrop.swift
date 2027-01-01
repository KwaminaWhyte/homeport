import SwiftUI

/// How far the player has swiped, in games: 1.5 is half way from the second to the third.
@MainActor @Observable final class Flow {
    var at = 0.0
    /// The pages that are there. A page is a lot to lay out, so only those that can be seen or reached by one swipe are.
    private(set) var pages: Set<Int> = []

    func need(_ some: [Int]) { if !pages.isSuperset(of: some) { pages.formUnion(some) } }
    /// The player has come to rest at a page: the ones beside it are made ready, one at a time, and the others go.
    func settle(at place: Int, of count: Int) async {
        need([place])
        try? await Task.sleep(for: .milliseconds(900)) // when every spring is done
        let near = [place, place + 1, place - 1].filter((0..<count).contains)
        for one in near {
            if Task.isCancelled { return }
            need([one])
            try? await Task.sleep(for: .milliseconds(60))
        }
        if !Task.isCancelled, pages != Set(near) { pages = Set(near) }
    }
    func leave() { pages = [] }
}

/// The Mac's own frosted glass, showing what is behind the window.
private struct Frost: NSViewRepresentable {
    func makeNSView(context: Context) -> NSVisualEffectView {
        let view = NSVisualEffectView()
        view.material = .hudWindow
        view.blendingMode = .behindWindow
        view.state = .active
        return view
    }
    func updateNSView(_ view: NSVisualEffectView, context: Context) {}
}

/// Dark glass lit by the game's color, with its picture melted into it. Between two games it is between the two.
struct Backdrop: View {
    let games: [Game]
    @ObservedObject var library: Library
    let flow: Flow
    @Environment(\.accessibilityReduceTransparency) private var solid
    @Environment(\.colorSchemeContrast) private var contrast

    var body: some View {
        let clear = !solid && contrast != .increased
        let at = min(max(flow.at, 0), Double(max(games.count - 1, 0))), low = Int(at), part = at - Double(low)
        let tint = games.isEmpty ? Look.violet : games[low].color.blended(with: games[min(low + 1, games.count - 1)].color, by: part)
        ZStack {
            if clear { Frost() }
            Look.ink.opacity(clear ? 0.5 : 1)
            LinearGradient(colors: [tint.opacity(clear ? 0.62 : 0.85), tint.opacity(0.18)], startPoint: .topTrailing, endPoint: .bottomLeading)
            ForEach([low, low + 1].filter(games.indices.contains), id: \.self) { index in
                if let picture = library.blur(games[index]) {
                    GeometryReader { place in
                        Image(nsImage: picture).resizable().interpolation(.high).scaledToFill()
                            .frame(width: place.size.width, height: place.size.height).clipped()
                    }
                    .opacity((clear ? 0.34 : 0.45) * (1 - abs(at - Double(index))))
                }
            }
            // The words are on the left, so it is darkest there.
            LinearGradient(colors: [Look.ink.opacity(clear ? 0.62 : 0.88), Look.ink.opacity(0.12)], startPoint: .leading, endPoint: .trailing)
            LinearGradient(colors: [.clear, Look.ink.opacity(clear ? 0.5 : 0.85)], startPoint: .center, endPoint: .bottom)
        }
        .ignoresSafeArea()
        .accessibilityHidden(true)
    }
}
