import SwiftUI

/// The game's own picture, or the porthole to drop a copy into until there is one. When the app is made, the porthole opens onto it.
struct Stage: View {
    let game: Game
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    let held: Held?
    let space: Namespace.ID

    private var busy: Bool { maker.working == game.id || (maker.working == "" && here) }
    private var here: Bool { chosen.game?.id == game.id }
    private var glad: Bool { chosen.glad == game.id }

    var body: some View {
        ZStack {
            if busy || glad {
                making.zIndex(1).transition(.asymmetric(insertion: .opacity, removal: .gone))
            } else if let picture = library.picture(game) {
                Picture(game: game, picture: picture, chosen: chosen, app: library.apps[game.id], space: space).transition(.hatch)
            } else {
                empty.transition(.opacity.combined(with: .scale(scale: 0.96)))
            }
        }
        .animation(Motion.open, value: busy).animation(Motion.open, value: glad).animation(Motion.open, value: library.apps[game.id])
    }

    private var making: some View {
        VStack(spacing: 0) {
            Porthole(size: 230, done: glad ? 1 : maker.done, mood: glad ? .glad : .busy, alive: here)
            Text(glad ? "Ready to play" : maker.step).font(Look.label(17)).contentTransition(.opacity).animation(Motion.quick, value: glad ? "" : maker.step).padding(.top, 24)
            Text(glad || maker.done < 0.02 ? " " : "\(Int(maker.done * 100))%").font(Look.label(14)).monospacedDigit().foregroundStyle(Look.quiet)
                .contentTransition(.numericText(value: maker.done)).animation(Motion.settle, value: maker.done).padding(.top, 4)
            if maker.working == game.id && !glad { NetworkChoice(game: game, support: library.support, chosen: chosen).padding(.top, 18) }
            Button("Stop") { maker.stop() }.buttonStyle(GlassButton(height: 36)).keyboardShortcut(here ? .cancelAction : nil).opacity(glad ? 0 : 1).padding(.top, 18)
        }
        .accessibilityElement(children: .contain)
        .accessibilityLabel(maker.step).accessibilityValue("\(Int(maker.done * 100)) percent")
    }

    private var empty: some View {
        VStack(spacing: 0) {
            let eager = here && held?.good == true
            Porthole(size: 230, mood: eager ? .eager : .calm, alive: here)
                .scaleEffect(eager && !Motion.still ? 1.07 : 1).animation(Motion.settle, value: eager)
            Text(here ? held?.words ?? "Drop your copy here" : "Drop your copy here").font(Look.title(20)).contentTransition(.opacity)
                .multilineTextAlignment(.center).animation(Motion.quick, value: held).padding(.top, 24)
            Text("Its folder, .zip or .exe. It stays on your Mac.").foregroundStyle(Look.quiet).padding(.top, 4)
            GlassGroup(spacing: 10) {
                HStack(spacing: 10) {
                    if let from = game.download {
                        Button { chosen.download(game) } label: { Label("Download it free", systemImage: "arrow.down") }.buttonStyle(MainButton())
                            .help("From \(from.site)")
                        Button("Choose…") { chosen.choose(for: game) }.buttonStyle(GlassButton())
                    } else {
                        Button("Choose your copy…") { chosen.choose(for: game) }.buttonStyle(MainButton())
                    }
                }
            }
            .padding(.top, 20)
            if let from = game.download {
                Text(from.size.isEmpty ? "From \(from.site)" : "\(from.size), from \(from.site)").font(.system(size: 12)).foregroundStyle(Look.quiet).padding(.top, 12)
            }
            NetworkChoice(game: game, support: library.support, chosen: chosen).padding(.top, 20)
        }
        .disabled(chosen.works.has(game.id))
    }
}

/// It leans toward the pointer. Click plays, a pinch or the space bar makes it large, and it can be dragged to the Dock.
private struct Picture: View {
    let game: Game, picture: NSImage
    @ObservedObject var chosen: Chosen
    let app: URL?, space: Namespace.ID
    @State private var lean: CGPoint? // of the pointer in the picture, each side from -1 to 1
    @GestureState private var pinch = 1.0

    var body: some View {
        let x = Motion.still ? 0 : lean?.x ?? 0, y = Motion.still ? 0 : lean?.y ?? 0, near = lean != nil
        ZStack {
            if !(chosen.peeking && chosen.game?.id == game.id) {
                Image(nsImage: picture).resizable().interpolation(.medium).scaledToFit()
                    .overlay { // light on the glass
                        RadialGradient(colors: [.white.opacity(near ? 0.16 : 0), .clear], center: UnitPoint(x: (x + 1) / 2, y: (y + 1) / 2), startRadius: 0, endRadius: 320)
                            .blendMode(.plusLighter)
                    }
                    .overlay {
                        Image(systemName: "play.fill").font(.system(size: 26)).offset(x: 2).frame(width: 76, height: 76)
                            .glass(in: .circle)
                            .opacity(near ? 1 : 0).scaleEffect(near || Motion.still ? 1 : 0.8)
                    }
                    .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
                    .overlay(RoundedRectangle(cornerRadius: 16, style: .continuous).strokeBorder(.white.opacity(near ? 0.3 : 0.14)))
                    .matchedGeometryEffect(id: "picture \(game.id)", in: space)
                    .shadow(color: .black.opacity(0.5), radius: near ? 38 : 28, x: -x * 8, y: 16 - y * 6)
                    .transition(.asymmetric(insertion: .solid, removal: .identity))
            } else { Image(nsImage: picture).resizable().scaledToFit().hidden() } // keeps its place
        }
        .rotation3DEffect(.degrees(x * 5), axis: (0, 1, 0), perspective: 0.5)
        .rotation3DEffect(.degrees(-y * 5), axis: (1, 0, 0), perspective: 0.5)
        .scaleEffect(pinch)
        .overlay { GeometryReader { room in
            Color.clear.contentShape(Rectangle())
                .onContinuousHover { phase in
                    withAnimation(Motion.follow) {
                        if case .active(let at) = phase { lean = CGPoint(x: at.x / room.size.width * 2 - 1, y: at.y / room.size.height * 2 - 1) } else { lean = nil }
                    }
                }
                .onTapGesture { chosen.play(game) }
                .onDrag { app.map { NSItemProvider(object: $0 as NSURL) } ?? NSItemProvider() } preview: {
                    if let app { Icon(app: app) }
                }
        } }
        .gesture(MagnifyGesture()
            .updating($pinch) { value, now, _ in now = Motion.still ? 1 : 1 + (value.magnification - 1) * (value.magnification > 1 ? 0.35 : 0.15) }
            .onEnded { if $0.magnification > 1.2 { chosen.peek(true) } })
        .animation(Motion.quick, value: pinch == 1)
        .contextMenu { GameActions(game: game, library: chosen.library, maker: chosen.maker, chosen: chosen) }
        .help("Click to play. Pinch or press Space for a larger picture. Drag it to the Dock to keep it there.")
        .accessibilityElement().accessibilityLabel("A picture of \(game.title)").accessibilityAddTraits(.isButton)
        .accessibilityAction { chosen.play(game) }
    }
}

/// Under the pointer while the picture is dragged. A view of its own, because macOS takes its time to find an icon and few drag it.
private struct Icon: View {
    let app: URL
    var body: some View { Image(nsImage: NSWorkspace.shared.icon(forFile: app.path)) }
}

/// The picture as large as the window allows.
struct Peek: View {
    let library: Library
    @ObservedObject var chosen: Chosen
    let space: Namespace.ID
    @GestureState private var pinch = 1.0

    var body: some View {
        ZStack { // the back fades, the picture flies
            if chosen.peeking, let game = chosen.game, let picture = library.picture(game) {
                Rectangle().fill(.ultraThinMaterial).overlay(Look.ink.opacity(0.45)).ignoresSafeArea()
                    .onTapGesture { chosen.peek(false) }
                    .transition(.opacity).accessibilityHidden(true)
                Image(nsImage: picture).resizable().interpolation(.medium).scaledToFit()
                    .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
                    .overlay(RoundedRectangle(cornerRadius: 16, style: .continuous).strokeBorder(.white.opacity(0.18)))
                    .matchedGeometryEffect(id: "picture \(game.id)", in: space)
                    .shadow(color: .black.opacity(0.6), radius: 50, y: 20)
                    .scaleEffect(pinch)
                    .padding(.horizontal, 40).padding(.top, 52).padding(.bottom, 40)
                    .onTapGesture { chosen.peek(false) }
                    .transition(.solid).zIndex(1)
                    .accessibilityLabel("A picture of \(game.title)")
                    .accessibilityAddTraits(.isModal).accessibilityAction(.escape) { chosen.peek(false) }
            }
        }
        .gesture(MagnifyGesture()
            .updating($pinch) { value, now, _ in now = Motion.still ? 1 : min(value.magnification, 1 + (value.magnification - 1) * 0.2) }
            .onEnded { if $0.magnification < 0.85 { chosen.peek(false) } })
        .animation(Motion.quick, value: pinch == 1)
    }
}

/// From the porthole's circle, which is 60 above the middle, to the whole picture.
private struct Hatch: Shape {
    var open: Double
    var animatableData: Double { get { open } set { open = newValue } }
    func path(in box: CGRect) -> Path {
        let small = min(210, box.width, box.height), part = max(open, 0)
        let size = CGSize(width: small + (box.width - small) * part, height: small + (box.height - small) * part)
        let hole = CGRect(x: box.midX - size.width / 2, y: box.midY - 60 * (1 - part) - size.height / 2, width: size.width, height: size.height)
        return Path(roundedRect: hole.insetBy(dx: -60 * max(part - 0.9, 0) * 10, dy: -60 * max(part - 0.9, 0) * 10), cornerRadius: small / 2 * (1 - min(part, 1)) + 16)
    }
}
private struct HatchOpening: ViewModifier {
    let open: Double
    func body(content: Content) -> some View { content.clipShape(Hatch(open: open)).scaleEffect(0.92 + 0.08 * open) }
}
extension AnyTransition {
    /// Stays solid while it moves: two half clear copies of one picture look like a mistake.
    static var solid: AnyTransition { .modifier(active: Solid(seen: 0), identity: Solid(seen: 1)) }
    static var gone: AnyTransition { .modifier(active: Gone(part: 1), identity: Gone(part: 0)) }
    @MainActor static var hatch: AnyTransition { Motion.still ? .opacity : .asymmetric(insertion: .modifier(active: HatchOpening(open: 0), identity: HatchOpening(open: 1)), removal: .opacity.combined(with: .scale(scale: 0.9))) }
}
/// Grows and fades, and is wholly clear well before the end. The last step of a spring is not always drawn, and left a faint cat on the picture.
private struct Gone: ViewModifier, Animatable {
    var part: Double
    var animatableData: Double { get { part } set { part = newValue } }
    func body(content: Content) -> some View { content.scaleEffect(Motion.still ? 1 : 1 + 0.6 * part).opacity(1 - min(max(part, 0) * 1.4, 1)) }
}
private struct Solid: ViewModifier, Animatable {
    var seen: Double // something must change until the end, or the view is gone before it has moved
    var animatableData: Double { get { seen } set { seen = newValue } }
    func body(content: Content) -> some View { content.opacity(0.999 + 0.001 * seen) }
}
