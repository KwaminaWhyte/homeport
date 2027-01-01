import SwiftUI

/// Every game in the library, on one piece of glass. The one being looked at is open and shows its name.
struct Shelf: View {
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    @AppStorage("muteWaiting") private var muteWaiting = false
    @State private var pointer: CGFloat?
    @State private var wide = CGFloat.infinity
    @Namespace private var space
    private var moves: Animation? { chosen.page == .game ? Motion.settle : nil } // it stays while the player is elsewhere, and is still then

    var body: some View {
        HStack(spacing: 0) {
            ScrollViewReader { reader in
                ScrollView(.horizontal, showsIndicators: false) { tiles.onGeometryChange(for: CGFloat.self) { $0.size.width } action: { wide = $0 } }
                    .scrollBounceBehavior(.basedOnSize)
                    .frame(maxWidth: wide) // no wider than its tiles: with few games the glass ends after them
                    .onAppear { reader.scrollTo(chosen.id, anchor: .center) }
                    .onChange(of: chosen.id) { withAnimation(moves) { reader.scrollTo(chosen.id, anchor: .center) } }
            }
            Rectangle().fill(Look.edge).frame(width: 1, height: 40)
            Button { chosen.choose() } label: {
                Image(systemName: "plus").font(.system(size: 18, weight: .bold)).frame(width: 60, height: 72).contentShape(Rectangle())
            }
            .buttonStyle(Lift())
            .help("Add a game: its folder, .zip or .exe").accessibilityLabel("Add a game")
        }
        .glass(in: .rect(cornerRadius: 24))
        .padding(.horizontal, 28).padding(.top, 10).padding(.bottom, 22)
    }

    private var tiles: some View {
        HStack(spacing: 4) {
            ForEach(chosen.games) { game in
                let open = game.id == chosen.game?.id
                Button { chosen.show(game.id) } label: {
                    Tile(game: game, picture: library.small(game), open: open, state: state(game), done: maker.working == game.id ? maker.done : nil,
                         playing: chosen.running.contains(game.id), muted: muteWaiting && library.apps[game.id] == nil)
                        .background { if open { RoundedRectangle(cornerRadius: 17, style: .continuous).fill(.white.opacity(0.15)).matchedGeometryEffect(id: "open", in: space) } }
                        .visualEffect { [pointer] view, place in // like the Dock, a little
                            let far = pointer.map { ($0 - place.frame(in: .named("shelf")).midX) / 75 } ?? 9
                            return view.scaleEffect(1 + 0.09 * exp(-far * far), anchor: .bottom)
                        }
                }
                .buttonStyle(Lift())
                .contextMenu { GameActions(game: game, library: library, maker: maker, chosen: chosen) }
                .help(game.title).id(game.id)
                .accessibilityLabel("\(game.title), \(state(game))").accessibilityAddTraits(open ? .isSelected : [])
            }
        }
        .padding(7)
        .coordinateSpace(.named("shelf"))
        .onContinuousHover(coordinateSpace: .named("shelf")) { phase in
            guard !Motion.still else { return }
            withAnimation(Motion.follow) { if case .active(let place) = phase { pointer = place.x } else { pointer = nil } }
        }
        .animation(moves, value: chosen.id)
    }

    private func state(_ game: Game) -> String {
        if maker.working == game.id { return "Making the app" }
        if chosen.works.has(game.id) { return "In the queue" }
        if chosen.running.contains(game.id) { return "Playing" }
        return library.apps[game.id] == nil ? "Add your copy" : "Ready to play"
    }
}

private struct Tile: View {
    let game: Game, picture: NSImage?, open: Bool, state: String, done: Double?, playing: Bool, muted: Bool

    var body: some View {
        HStack(spacing: 12) {
            ZStack {
                if let picture {
                    Image(nsImage: picture).resizable().interpolation(.medium).scaledToFill().grayscale(muted ? 1 : 0)
                } else {
                    let tones = muted ? [Color(white: 0.38), Color(white: 0.15)] : [game.color, game.color.blended(with: Look.ink, by: 0.45)]
                    LinearGradient(colors: tones, startPoint: .top, endPoint: .bottom)
                    if open { Image(systemName: "arrow.down").font(.system(size: 17, weight: .bold)) } else {
                        Text(game.title).font(Look.label(11)).multilineTextAlignment(.center).lineLimit(3).minimumScaleFactor(0.8).padding(5)
                    }
                }
                if let done {
                    Look.ink.opacity(0.6)
                    Circle().stroke(Look.cream.opacity(0.25), lineWidth: 4).frame(width: 28)
                    Circle().trim(from: 0, to: max(done, 0.04)).stroke(Look.cream, style: StrokeStyle(lineWidth: 4, lineCap: .round)).rotationEffect(.degrees(-90)).frame(width: 28)
                        .animation(Motion.settle, value: done)
                }
            }
            .frame(width: 78, height: 58).clipShape(RoundedRectangle(cornerRadius: 11, style: .continuous))
            .overlay(RoundedRectangle(cornerRadius: 11, style: .continuous).strokeBorder(Look.edge))
            .overlay(alignment: .bottomTrailing) { if playing { Circle().fill(Look.coral).frame(width: 9).overlay(Circle().stroke(Look.ink, lineWidth: 2)).offset(x: 2, y: 2) } }
            if open {
                VStack(alignment: .leading, spacing: 3) {
                    Text(game.title).font(Look.label(14))
                    Text(state).font(.system(size: 12)).foregroundStyle(done != nil || playing ? Look.coral : Look.quiet).contentTransition(.opacity)
                }
                .lineLimit(1).fixedSize().padding(.trailing, 12)
                .transition(.opacity.combined(with: .scale(scale: 0.9, anchor: .leading)))
            }
        }
        .padding(6)
        .contentShape(RoundedRectangle(cornerRadius: 17, style: .continuous))
    }
}
