import SwiftUI

/// One game: its words on the left, its picture on the right. The two move at different speeds when swiped.
struct GameView: View {
    let game: Game
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    let held: Held?
    let space: Namespace.ID

    private var app: URL? { library.apps[game.id] }
    private var here: Bool { chosen.game?.id == game.id }
    private var busy: Bool { maker.working == game.id || (maker.working == "" && here) }

    var body: some View {
        let still = Motion.still
        HStack(alignment: .center, spacing: 40) {
            ViewThatFits(in: .vertical) {
                words
                ScrollView { words.padding(.vertical, 8) }.scrollBounceBehavior(.basedOnSize)
            }
            .frame(maxWidth: 420, alignment: .leading)
            .scrollTransition(.interactive, axis: .horizontal) { view, phase in
                view.offset(x: still ? 0 : phase.value * 140).opacity(1 - min(abs(phase.value) * 1.5, 1))
            }
            Group {
                if here && app != nil && chosen.tab != .play {
                    Group { if chosen.tab == .settings { SettingsPanel(game: game, chosen: chosen, library: library) } else { SavesPanel(game: game, chosen: chosen) } }
                        .id(chosen.tab).panel(24).padding(.vertical, 6).transition(.opacity.combined(with: .offset(x: Motion.still ? 0 : 30)))
                } else {
                    VStack(alignment: .leading, spacing: 18) {
                        Stage(game: game, library: library, maker: maker, chosen: chosen, held: held, space: space).frame(maxWidth: .infinity).modifier(Arriving(from: here ? chosen.from : nil))
                        if app != nil && !busy && chosen.glad != game.id { notes.transition(.opacity) }
                    }
                    .transition(.opacity)
                }
            }
            .frame(maxWidth: 680).frame(maxWidth: .infinity, alignment: .trailing)
            .scrollTransition(.interactive, axis: .horizontal) { view, phase in
                view.scaleEffect(still ? 1 : 1 - abs(phase.value) * 0.12).opacity(1 - min(abs(phase.value), 1) * 0.8)
            }
        }
        .padding(.horizontal, 48)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .accessibilityHidden(!here)
    }

    private var words: some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(verbatim: game.origin).font(Look.label()).foregroundStyle(Look.quiet)
            Text(game.title).font(Look.title(56)).lineLimit(2).minimumScaleFactor(0.6).fixedSize(horizontal: false, vertical: true).padding(.top, 2)
                .accessibilityAddTraits(.isHeader)
            Text(game.about).font(.system(size: 16)).lineSpacing(3).fixedSize(horizontal: false, vertical: true).padding(.top, 8)
            if app != nil {
                playing.padding(.top, 22).transition(.opacity.combined(with: .move(edge: .leading)))
                PlaytimeLine(game: game, library: library, times: chosen.times, diary: chosen.diary).padding(.top, 12)
                LastTimeView(game: game, chosen: chosen, ends: chosen.ends).padding(.top, 14)
                RenewalView(game: game, chosen: chosen, library: library).padding(.top, 14)
            }
            if let trouble = maker.trouble, trouble.game == game.id {
                TroubleView(trouble: trouble, again: chosen.works.has(game.id) ? nil : { chosen.choose(for: game) }, mac: trouble.mac ? { chosen.go(.mac) } : nil,
                            anyway: trouble.anyway ? chosen.works.doubted(game.id).map { job in { chosen.again(job, game) } } : nil) { withAnimation(Motion.quick) { maker.trouble = nil } }
                    .padding(.top, 20).transition(.opacity.combined(with: .scale(scale: 0.96, anchor: .topLeading)))
            }
            Grid(alignment: .leading, horizontalSpacing: 16, verticalSpacing: 8) {
                ForEach(game.keys, id: \.self) { key in
                    GridRow {
                        Keys(text: key.first ?? "")
                        Text(key.last ?? "").font(.system(size: 13)).foregroundStyle(Look.quiet)
                    }
                    .accessibilityElement(children: .combine)
                }
            }
            .padding(.top, 26)
        }
        .animation(Motion.settle, value: app).animation(Motion.settle, value: maker.trouble)
    }

    private var notes: some View {
        HStack(alignment: .top, spacing: 16) {
            VStack(alignment: .leading, spacing: 4) {
                if !game.known.isEmpty { Text(game.known) }
                Text("Made from: \(game.program.version)")
            }
            Spacer(minLength: 0)
            Button("How does it run?") { chosen.rating = game }.buttonStyle(GlassButton(height: 32)).fixedSize().help("Tell others how this game runs on your Mac")
        }
        .font(.system(size: 13)).foregroundStyle(Look.quiet).fixedSize(horizontal: false, vertical: true)
    }

    private var playing: some View {
        let open = chosen.running.contains(game.id), soon = chosen.opening == game.id
        return GlassGroup(spacing: 10) {
            HStack(spacing: 10) {
                Button { chosen.play(game) } label: {
                    HStack(spacing: 8) {
                        if soon { ProgressView().controlSize(.small).tint(Look.ink).environment(\.colorScheme, .light) } else {
                            Image(systemName: open ? "arrow.up.forward.app.fill" : "play.fill").contentTransition(.symbolEffect(.replace))
                        }
                        Text(soon ? "Opening" : open ? "Go to the game" : "Play").contentTransition(.opacity)
                    }
                }
                .buttonStyle(MainButton()).keyboardShortcut(here && !chosen.peeking ? .defaultAction : nil)
                if open {
                    Button { chosen.quit(game) } label: {
                        if chosen.quitting.contains(game.id) { ProgressView().controlSize(.small) } else { Image(systemName: "stop.fill") }
                    }
                    .buttonStyle(GlassButton(round: true)).disabled(chosen.quitting.contains(game.id))
                    .help("Quit the game").accessibilityLabel("Quit \(game.title)").transition(.scale(scale: 0.8).combined(with: .opacity))
                }
                SetUpButtons(game: game, library: library, chosen: chosen).buttonStyle(GlassButton()).fixedSize()
                Menu { GameActions(game: game, library: library, maker: maker, chosen: chosen) } label: { Image(systemName: "ellipsis") }
                    .menuStyle(.button).buttonStyle(GlassButton(round: true)).menuIndicator(.hidden).fixedSize()
                    .help("More").accessibilityLabel("More")
            }
        }
        .disabled(busy)
    }
}

struct TroubleView: View {
    let trouble: Maker.Trouble
    let again: (() -> Void)?, mac: (() -> Void)?, anyway: (() -> Void)?, close: () -> Void
    @State private var shaken = 0.0

    var body: some View {
        HStack(alignment: .top, spacing: 10) {
            Image(systemName: "exclamationmark.triangle.fill").foregroundStyle(Look.coral)
            VStack(alignment: .leading, spacing: 3) {
                Text(trouble.text).font(Look.label(14))
                if !trouble.detail.isEmpty { Text(trouble.detail).font(.callout).foregroundStyle(Look.quiet).textSelection(.enabled).lineLimit(8) }
                HStack(spacing: 8) {
                    if let anyway { Button("Try anyway", action: anyway).buttonStyle(GlassButton(height: 32)) }
                    if let mac { Button("Check my Mac", action: mac).buttonStyle(GlassButton(height: 32)) } // another copy would not help
                    else if let again { Button("Choose another copy…", action: again).buttonStyle(GlassButton(height: 32)) }
                }
                .padding(.top, mac == nil && again == nil && anyway == nil ? 0 : 8)
            }
            Spacer(minLength: 0)
            Button(action: close) { Image(systemName: "xmark").font(.system(size: 11, weight: .bold)).frame(width: 28, height: 28).contentShape(Rectangle()) }
                .buttonStyle(.plain).foregroundStyle(Look.quiet).padding(-6).accessibilityLabel("Close")
        }
        .padding(14)
        .background(Look.coral.opacity(0.14), in: RoundedRectangle(cornerRadius: 16, style: .continuous))
        .overlay(RoundedRectangle(cornerRadius: 16, style: .continuous).strokeBorder(Look.coral.opacity(0.4)))
        .modifier(Shake(count: shaken))
        .onAppear { if !Motion.still { withAnimation(.linear(duration: 0.45)) { shaken = 1 } } }
    }
}
