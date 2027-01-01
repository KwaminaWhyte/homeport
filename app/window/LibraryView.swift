import SwiftUI

/// Every game, with a way to find one.
struct LibraryView: View {
    enum Show: String, CaseIterable { case all = "All", ready = "Ready", lacking = "Needs your copy" }
    enum Order: String, CaseIterable { case played = "Last played", most = "Most played", name = "Name", year = "Year" }

    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    @ObservedObject var diary: Diary
    @ObservedObject var times: Times
    @AppStorage("show") private var show = Show.all
    @AppStorage("order") private var order = Order.played
    @AppStorage("muteWaiting") private var muteWaiting = false
    @State private var words = ""
    @State private var columns = 3
    private enum Spot { case games, search }
    @FocusState private var spot: Spot?
    private var finding: Bool { spot == .search }
    private var here: Bool { chosen.page == .library } // it stays while the player is elsewhere, and is still then

    var body: some View {
        let games = found, last = latest
        VStack(spacing: 0) {
            Heading(title: "Library", words: count) {
                search
                Menu {
                    Picker("Sort by", selection: $order) { ForEach(Order.allCases, id: \.self) { Text($0.rawValue) } }.pickerStyle(.inline)
                } label: { Image(systemName: "arrow.up.arrow.down") }
                    .menuStyle(.button).menuIndicator(.hidden).buttonStyle(GlassButton(height: 38, round: true)).help("Sort by").accessibilityLabel("Sort by")
                Button { chosen.choose() } label: { Label("Add a game", systemImage: "plus") }.buttonStyle(GlassButton(height: 38))
            }
            if !library.problems.isEmpty {
                VStack(alignment: .leading, spacing: 4) {
                    Label("Some game recipes could not be loaded", systemImage: "exclamationmark.triangle.fill")
                        .font(Look.label(13)).foregroundStyle(Look.coral)
                    ForEach(library.problems, id: \.self) { Text($0).font(.system(size: 12)).foregroundStyle(Look.quiet).textSelection(.enabled) }
                }
                .padding(12).frame(maxWidth: .infinity, alignment: .leading).panel().padding(.horizontal, 28).padding(.bottom, 8)
            }
            ScrollViewReader { reader in
            ScrollView {
                VStack(alignment: .leading, spacing: 20) {
                    if let last { Continue(game: last, library: library, chosen: chosen, date: times.last(last.id, diary), time: times.total(last.id)).transition(.opacity) }
                    Choice(values: [(Show.all, "All \(chosen.games.count)"), (Show.ready, "Ready \(library.apps.count)"), (Show.lacking, "Needs your copy \(max(chosen.games.count - library.apps.count, 0))")], value: $show)
                    if games.isEmpty { nothing } else {
                        LazyVGrid(columns: [GridItem(.adaptive(minimum: 196, maximum: 280), spacing: 18)], spacing: 20) {
                            ForEach(games) { game in
                                Card(game: game, library: library, maker: maker, chosen: chosen, works: chosen.works, chosenHere: here && chosen.game?.id == game.id && !finding,
                                     muted: muteWaiting && library.apps[game.id] == nil)
                                    .transition(.opacity.combined(with: .scale(scale: 0.94)))
                            }
                        }
                        .onGeometryChange(for: Int.self) { max(Int(($0.size.width + 18) / (196 + 18)), 1) } action: { columns = $0 }
                    }
                }
                .padding(.horizontal, 28).padding(.top, 14).padding(.bottom, 34)
                .animation(Motion.settle, value: games).animation(Motion.settle, value: show)
            }
            .fading()
            .onChange(of: chosen.id) { _, new in if here, let new { withAnimation(Motion.settle) { reader.scrollTo(new) } } }
            .onChange(of: here) { if here, let id = chosen.id { reader.scrollTo(id) } } // it may have changed on the games' own pages
            }
        }
        .focusable().focusEffectDisabled().focused($spot, equals: .games)
        .onChange(of: chosen.page, initial: true) { if chosen.page == .library { spot = .games } }
        .background { Button("Find") { spot = .search }.keyboardShortcut("f").opacity(0).accessibilityHidden(true) }
        .onKeyPress(keys: [.leftArrow, .rightArrow, .upArrow, .downArrow]) { press in
            guard !finding else { return .ignored }
            move(press.key == .leftArrow ? -1 : press.key == .rightArrow ? 1 : press.key == .upArrow ? -columns : columns, games)
            return .handled
        }
        .onKeyPress(.return) {
            guard let game = chosen.game, games.contains(game) else { return .ignored }
            chosen.open(game)
            return .handled
        }
    }

    private var count: String {
        let ready = library.apps.count, all = chosen.games.count
        return ready == 0 ? "Add any Windows game that you have. These \(all) were tried." : "\(ready) of \(all) games ready to play"
    }

    private var found: [Game] {
        chosen.games.filter { game in
            (show == .all || (library.apps[game.id] != nil) == (show == .ready))
                && (words.isEmpty || "\(game.title) \(game.origin)".localizedStandardContains(words))
        }.sorted { a, b in
            switch order {
            case .name: return a.title.localizedStandardCompare(b.title) == .orderedAscending
            case .year: return (a.year ?? .max, a.title) < (b.year ?? .max, b.title)
            case .most where times.total(a.id) != times.total(b.id): return times.total(a.id) > times.total(b.id)
            case .played, .most: // then those that can be played, then the rest
                let when = { (g: Game) in library.apps[g.id] == nil ? Date.distantPast : times.last(g.id, diary) ?? Date(timeIntervalSince1970: 0) }
                return when(a) == when(b) ? a.title.localizedStandardCompare(b.title) == .orderedAscending : when(a) > when(b)
            }
        }
    }

    private var latest: Game? {
        guard words.isEmpty, show != .lacking else { return nil }
        return times.recent(library, diary, most: 1).first
    }

    private func move(_ by: Int, _ games: [Game]) {
        guard !games.isEmpty else { return }
        guard let at = games.firstIndex(where: { $0.id == chosen.game?.id }) else { return chosen.show(games[0].id) }
        if games.indices.contains(at + by) { chosen.show(games[at + by].id) }
    }

    private var search: some View {
        HStack(spacing: 7) {
            Image(systemName: "magnifyingglass").foregroundStyle(Look.quiet)
            TextField("Find a game", text: $words).textFieldStyle(.plain).focused($spot, equals: .search).onExitCommand { words = ""; spot = .games }
                .onSubmit { if let first = found.first { chosen.open(first) } }
            if !words.isEmpty {
                Button { words = "" } label: { Image(systemName: "xmark.circle.fill") }.buttonStyle(.plain).foregroundStyle(Look.quiet).accessibilityLabel("Clear")
            }
        }
        .font(.system(size: 13)).padding(.horizontal, 13).frame(width: 190, height: 38)
        .glass(in: .capsule)
    }

    private var nothing: some View {
        VStack(spacing: 14) {
            Porthole(size: 130)
            Text(words.isEmpty ? (show == .ready ? "No game is ready yet" : "You have them all") : "No game called \u{201C}\(words)\u{201D}").font(Look.title(20))
            if !words.isEmpty {
                Text("If you have a copy, Homeport can tell you what it would need.").foregroundStyle(Look.quiet)
                Button("Check a game") { chosen.go(.check) }.buttonStyle(MainButton()).padding(.top, 4)
            }
        }
        .frame(maxWidth: .infinity).padding(.top, 40)
    }
}

/// The game that was played last, one press away.
private struct Continue: View {
    let game: Game
    @ObservedObject var library: Library
    @ObservedObject var chosen: Chosen
    let date: Date?, time: TimeInterval

    var body: some View {
        HStack(spacing: 22) {
            Cover(game: game, picture: library.small(game)).frame(width: 176, height: 124).clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
            VStack(alignment: .leading, spacing: 4) {
                Text(chosen.running.contains(game.id) ? "Playing now" : "Continue playing").font(Look.label()).foregroundStyle(chosen.running.contains(game.id) ? Look.coral : Look.quiet)
                Text(game.title).font(Look.title(27)).lineLimit(1).minimumScaleFactor(0.7)
                if let date { Text("Last played \(date.formatted(.relative(presentation: .named)))\(time >= 60 ? ", \(Playtime.words(time)) in all" : "")").font(.system(size: 13)).foregroundStyle(Look.quiet) }
            }
            Spacer(minLength: 0)
            Button { chosen.play(game) } label: { Label(chosen.running.contains(game.id) ? "Go to the game" : "Play", systemImage: chosen.running.contains(game.id) ? "arrow.up.forward.app.fill" : "play.fill") }
                .buttonStyle(MainButton()).disabled(chosen.opening != nil).padding(.trailing, 10)
        }
        .padding(12)
        .background {
            LinearGradient(colors: [game.color.opacity(0.5), game.color.opacity(0.12)], startPoint: .leading, endPoint: .trailing).clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
        }
        .panel(24)
        .contentShape(RoundedRectangle(cornerRadius: 24, style: .continuous)).onTapGesture { chosen.open(game) }
        .contextMenu { GameActions(game: game, library: library, maker: chosen.maker, chosen: chosen) }
    }
}

/// A game's picture, or its name on its color.
struct Cover: View {
    let game: Game, picture: NSImage?
    var named = true, muted = false

    var body: some View {
        if let picture {
            Color.clear.overlay { Image(nsImage: picture).resizable().interpolation(.medium).scaledToFill() }.clipped()
                .grayscale(muted ? 1 : 0)
        } else {
            let tones = muted ? [Color(white: 0.38), Color(white: 0.15)] : [game.color, game.color.blended(with: Look.ink, by: 0.5)]
            LinearGradient(colors: tones, startPoint: .topLeading, endPoint: .bottomTrailing)
                .overlay { if named { Text(game.title).font(Look.title(19)).multilineTextAlignment(.center).lineLimit(3).minimumScaleFactor(0.6).padding(14) } }
        }
    }
}

private struct Card: View {
    let game: Game
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    @ObservedObject var works: Works
    let chosenHere: Bool
    let muted: Bool
    @State private var near = false
    @State private var middle = UnitPoint.center

    var body: some View {
        let there = library.apps[game.id] != nil, making = maker.working == game.id
        Button { chosen.open(game, from: middle) } label: {
            VStack(alignment: .leading, spacing: 10) {
                Cover(game: game, picture: library.small(game), muted: muted)
                    .aspectRatio(4 / 3, contentMode: .fit)
                    .overlay { if making { ring } }
                    .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
                    .overlay(RoundedRectangle(cornerRadius: 16, style: .continuous).strokeBorder(chosenHere ? Look.cream : Look.edge, lineWidth: chosenHere ? 2 : 1))
                    .shadow(color: .black.opacity(near ? 0.5 : 0.28), radius: near ? 22 : 10, y: near ? 12 : 5)
                VStack(alignment: .leading, spacing: 2) {
                    Text(game.title).font(Look.label(15)).lineLimit(1)
                    Text(state(there, making)).font(.system(size: 12)).foregroundStyle(making || chosen.running.contains(game.id) ? Look.coral : Look.quiet).lineLimit(1)
                }
                .padding(.horizontal, 4)
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(Lift())
        .overlay(alignment: .topTrailing) {
            if there && !making {
                Button { chosen.play(game) } label: { Image(systemName: "play.fill").offset(x: 1) }
                    .buttonStyle(GlassButton(height: 44, round: true)).padding(10).help("Play \(game.title)").accessibilityLabel("Play \(game.title)")
                    .opacity(near ? 1 : 0).scaleEffect(near || Motion.still ? 1 : 0.8)
            }
        }
        .scaleEffect(near && !Motion.still ? 1.025 : 1)
        .onHover { over in withAnimation(Motion.quick) { near = over } }
        .onGeometryChange(for: UnitPoint.self) { place in
            let at = place.frame(in: .named("page")), room = place.bounds(of: .named("page"))?.size ?? CGSize(width: 1, height: 1)
            return UnitPoint(x: at.midX / max(room.width, 1), y: at.midY / max(room.height, 1))
        } action: { middle = $0 }
        .contextMenu { GameActions(game: game, library: library, maker: maker, chosen: chosen) }
        .accessibilityLabel("\(game.title), \(state(there, making))")
    }

    private var ring: some View {
        ZStack {
            Look.ink.opacity(0.55)
            Circle().stroke(Look.cream.opacity(0.25), lineWidth: 6).frame(width: 52)
            Circle().trim(from: 0, to: max(maker.done, 0.04)).stroke(Look.cream, style: StrokeStyle(lineWidth: 6, lineCap: .round)).rotationEffect(.degrees(-90)).frame(width: 52)
                .animation(Motion.settle, value: maker.done)
        }
    }

    private func state(_ there: Bool, _ making: Bool) -> String {
        if making { return maker.step }
        if works.has(game.id) { return "In the queue" }
        if chosen.running.contains(game.id) { return "Playing" }
        return there ? "Ready to play" : game.download == nil ? "Needs your copy" : "Free to download"
    }
}
