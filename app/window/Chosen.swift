import Combine
import SwiftUI

/// Where the player is in Homeport.
enum Page: String, CaseIterable, Identifiable {
    case library, check, activity, game, mac, limits // the last three are reached from the others and from the menus
    var id: String { rawValue }
    var name: String { ["library": "Library", "check": "Check a Game", "activity": "Activity", "game": "Game", "mac": "Check My Mac", "limits": "What Homeport Cannot Do"][rawValue]! }
    var symbol: String { ["library": "square.grid.2x2.fill", "check": "magnifyingglass", "activity": "clock.fill", "game": "gamecontroller.fill", "mac": "stethoscope", "limits": "exclamationmark.circle"][rawValue]! }
}

/// What a game's page shows beside its name.
enum Tab: String, CaseIterable, Identifiable {
    case play = "Play", settings = "Settings", saves = "Saves"
    var id: String { rawValue }
}

/// What the player is looking at, and what they can do with it.
@MainActor final class Chosen: ObservableObject {
    struct Removed: Equatable { let game: Game, from: URL, trash: URL }

    @Published private(set) var page: Page
    @Published var tab = Tab.play
    @Published private(set) var from = UnitPoint.center     // the card that a game's page grows out of
    @Published var id: String?
    @Published var peeking = false                          // the picture fills the window
    @Published var report: Report?                          // the check being read
    @Published private(set) var checking: String?           // the file being checked
    @Published private(set) var glad: String?               // just made: the cat smiles for a moment before the hatch opens
    @Published private(set) var opening: String?            // pressed Play, not there yet
    @Published private(set) var running: Set<String> = []
    @Published private(set) var removed: Removed?           // can still be put back
    @Published private(set) var note: String?               // a few words that go away by themselves
    @Published var problem: String?
    @Published var rating: Game?                            // being asked how it runs
    @Published var stuck: Game?                             // asked to quit, and still there
    @Published private(set) var quitting: Set<String> = []
    @Published var welcoming: Bool
    let library: Library, maker: Maker, works: Works, mac: MacLook, keeper: Keeper, times: Times, ends: Ends
    var diary: Diary { works.diary }
    /// Playable games come first. The order holds until the next start, so that nothing moves under the player's hand; a new one comes last.
    @Published private(set) var games: [Game]

    var game: Game? { games.first { $0.id == id } ?? games.first }
    var place: Int { games.firstIndex { $0.id == game?.id } ?? 0 }
    private var watching: Set<AnyCancellable> = []

    init(_ library: Library, _ maker: Maker, _ works: Works) {
        self.library = library
        self.maker = maker
        self.works = works
        mac = MacLook(library)
        keeper = Keeper(library)
        times = Times(library)
        ends = Ends(library)
        games = library.games.filter { library.apps[$0.id] != nil } + library.games.filter { library.apps[$0.id] == nil }
        let start = UserDefaults.standard
        let wanted = start.string(forKey: "select")
        page = start.string(forKey: "page").flatMap(Page.init) ?? .library
        welcoming = !start.bool(forKey: "welcomed") && library.apps.isEmpty
        id = games.first { $0.id == wanted }?.id ?? games.first?.id
        works.made = { [weak self] in self?.finish($0) }
        NSWorkspace.shared.publisher(for: \.runningApplications).receive(on: RunLoop.main).sink { [weak self] now in
            MainActor.assumeIsolated { self?.look(now) }
        }.store(in: &watching)
        library.$games.dropFirst().sink { [weak self] now in MainActor.assumeIsolated { self?.take(now) } }.store(in: &watching)
        maker.$unknown.compactMap { $0 }.receive(on: RunLoop.main).sink { [weak self] report in // dropped, and there is no game in it
            MainActor.assumeIsolated {
                self?.report = report
                self?.go(.check)
            }
        }.store(in: &watching)
    }

    /// The player added a game, or took one away.
    private func take(_ now: [Game]) {
        let new = Dictionary(uniqueKeysWithValues: now.map { ($0.id, $0) }), old = Set(games.map(\.id)), was = place
        let after = games.compactMap { new[$0.id] } + now.filter { !old.contains($0.id) }
        guard after != games else { return }
        if let id, new[id] == nil { self.id = after.isEmpty ? nil : after[min(was, after.count - 1)].id }
        games = after
    }

    private func look(_ apps: [NSRunningApplication] = NSWorkspace.shared.runningApplications) {
        let marks = apps.filter { !$0.isTerminated }.compactMap(\.bundleIdentifier)
        let now = Set(games.map(\.id).filter { marks.contains("local.homeport.\($0)") })
        guard now != running else { return }
        now.union(running).forEach(diary.play) // when it was opened, and when it was closed
        keeper.played(running.subtracting(now))
        Task { await times.look(); await ends.look() }
        withAnimation(Motion.quick) { running = now }
    }

    // -- Going from place to place

    func go(_ new: Page) {
        guard new != page else { return }
        peek(false)
        withAnimation(Motion.settle) { page = new }
    }
    /// A game's own page, growing out of the card at `from`.
    func open(_ game: Game, from card: UnitPoint = .center, tab new: Tab = .play) {
        from = card
        tab = new
        id = game.id
        go(.game)
    }
    func show(_ new: String) {
        guard new != id else { return }
        withAnimation(Motion.settle) { id = new }
    }
    var hasNext: Bool { place + 1 < games.count }
    var hasPrevious: Bool { place > 0 }
    func step(_ by: Int) {
        let to = place + by
        if games.indices.contains(to) { show(games[to].id) }
    }
    func peek(_ on: Bool) {
        guard on != peeking, !on || (page == .game && tab == .play && game.flatMap(library.picture) != nil) else { return }
        withAnimation(Motion.settle) { peeking = on }
    }
    func welcomed() {
        UserDefaults.standard.set(true, forKey: "welcomed")
        withAnimation(Motion.settle) { welcoming = false }
    }
    /// Escape: past the welcome, out of the picture, then back to all games.
    func back() { if welcoming { welcomed() } else if peeking { peek(false) } else if page == .game || page == .mac || page == .limits { go(.library) } }

    func say(_ words: String) {
        withAnimation(Motion.settle) { note = words }
        Task {
            try? await Task.sleep(for: .seconds(3))
            if note == words { withAnimation(Motion.settle) { note = nil } }
        }
    }

    // -- Adding

    func add(_ copy: URL, to game: Game? = nil) { begin(works.add(copy, game: game), game) }
    func download(_ game: Game) { begin(works.add(nil, game: game), game) }
    /// Makes a game once more from what it was made from, or from the player's copy when that is gone.
    func renew(_ game: Game) {
        guard !running.contains(game.id), !works.has(game.id) else { return }
        switch works.source(game) {
        case .copy(let copy): add(copy, to: game)
        case .download: download(game)
        case .gone(let last):
            let words = last.map { "“\($0.lastPathComponent)”, which \(game.title) was made from, is not there any more." } ?? "Homeport does not know what \(game.title) was made from."
            if let copy = pick("\(words) Choose your copy of the game: its folder, .zip or .exe.", "Convert Again") { add(copy, to: game) }
        }
    }
    func renewing(_ game: Game) -> String { works.source(game) == .download ? "Download and convert again" : "Convert again" }
    func again(_ job: Job, _ game: Game) { begin(works.again(job), game) }

    /// The first in the queue is shown being made. Others wait without taking the player away from what they do.
    private func begin(_ job: Job?, _ game: Game?) {
        guard let job else { return }
        peek(false)
        if works.current == job.id {
            if let game { open(game) } else { tab = .play; go(.game) }
        } else { say("\(job.title) is next in the queue") }
    }

    private func finish(_ made: String) {
        Touch.done()
        if !NSApp.isActive { NSApp.requestUserAttention(.informationalRequest) } // a large game takes minutes
        guard page == .game, id == made else { return say("\(games.first { $0.id == made }?.title ?? "The game") is ready to play") }
        glad = made
        Task { try? await Task.sleep(for: .milliseconds(900)); glad = nil }
    }

    private func pick(_ message: String, _ prompt: String) -> URL? {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.message = message
        panel.prompt = prompt
        return panel.runModal() == .OK ? panel.url : nil
    }
    func choose(for game: Game? = nil) {
        if let copy = pick("Choose the folder, .zip or .exe of \(game?.title ?? "your game").", "Add") { add(copy, to: game) }
    }

    // -- Checking

    func chooseCheck() { if let copy = pick("Choose anything: a game's folder, .zip, .exe, archive or disc image.", "Check") { check(copy) } }
    func check(_ copy: URL) {
        guard checking == nil else { return }
        go(.check)
        withAnimation(Motion.settle) { checking = copy.lastPathComponent; report = nil }
        Task {
            let found = await maker.check(copy)
            if let found { diary.remember(found) } else { problem = "\(copy.lastPathComponent) could not be read." }
            withAnimation(Motion.settle) { report = found; checking = nil }
        }
    }

    // -- A game that is there

    /// Opens the game, or brings it to the front if it is open. What is told when that fails needs Homeport's window.
    func play(_ game: Game, failed: (() -> Void)? = nil) {
        guard let app = library.apps[game.id], opening == nil, maker.working != game.id else { return }
        withAnimation(Motion.quick) { opening = game.id }
        Task {
            do { _ = try await NSWorkspace.shared.openApplication(at: app, configuration: NSWorkspace.OpenConfiguration()) } catch { problem = error.localizedDescription; failed?() }
            look()
            withAnimation(Motion.quick) { opening = nil }
        }
    }

    private func copies(_ game: Game) -> [NSRunningApplication] { NSRunningApplication.runningApplications(withBundleIdentifier: "local.homeport.\(game.id)") }

    /// Asks the game to quit, as its own close button does. One that does not answer can then be ended from outside.
    func quit(_ game: Game) {
        guard !quitting.contains(game.id) else { return }
        withAnimation(Motion.quick) { _ = quitting.insert(game.id) }
        copies(game).forEach { $0.terminate() }
        Task {
            for _ in 0..<20 where !copies(game).isEmpty { try? await Task.sleep(for: .milliseconds(300)) }
            withAnimation(Motion.quick) { _ = quitting.remove(game.id) }
            if !copies(game).isEmpty { stuck = game }
        }
    }
    func force(_ game: Game) { ends.force(game.id); copies(game).forEach { $0.forceTerminate() } }

    func reveal(_ game: Game) { if let app = library.apps[game.id] { NSWorkspace.shared.activateFileViewerSelecting([app]) } }

    /// Into the Trash at once, with a way back, and no question first.
    func remove(_ game: Game) {
        guard let app = library.apps[game.id] else { return }
        peek(false)
        Task {
            do {
                guard let trash = try await library.remove(game) else { return }
                let now = Removed(game: game, from: app, trash: trash)
                withAnimation(Motion.settle) { removed = now; tab = .play }
                try? await Task.sleep(for: .seconds(10))
                if removed == now { forget() }
            } catch { problem = error.localizedDescription }
        }
    }

    /// One that the player added and that never became an app.
    func forget(_ game: Game) {
        if maker.trouble?.game == game.id { maker.trouble = nil }
        withAnimation(Motion.settle) { library.forget(game) }
        if page == .game { go(.library) }
        say("\(game.title) is not in the library any more")
    }

    func putBack() {
        guard let back = removed else { return }
        do {
            try FileManager.default.moveItem(at: back.trash, to: back.from)
            withAnimation(Motion.open) { library.refresh() }
            show(back.game.id)
        } catch { problem = "\(back.game.title) could not be put back. It is still in the Trash." }
        forget()
    }

    func forget() { withAnimation(Motion.settle) { removed = nil } }
}

/// What can be done with one game, in its menus.
struct GameActions: View {
    let game: Game
    @ObservedObject var library: Library
    @ObservedObject var maker: Maker
    @ObservedObject var chosen: Chosen
    var shortcuts = false

    var body: some View {
        let there = library.apps[game.id] != nil, busy = chosen.works.has(game.id)
        Button(chosen.running.contains(game.id) ? "Go to \(game.title)" : "Play \(game.title)") { chosen.play(game) }
            .keyboardShortcut(shortcuts ? KeyboardShortcut("p") : nil).disabled(!there || maker.working == game.id)
        if chosen.running.contains(game.id) { Button("Quit \(game.title)") { chosen.quit(game) }.disabled(chosen.quitting.contains(game.id)) }
        SetUpButtons(game: game, library: library, chosen: chosen)
        Button("Show the Picture") { chosen.open(game); chosen.peek(true) }
            .keyboardShortcut(shortcuts ? KeyboardShortcut("y") : nil).disabled(!there)
        Button("Settings for This Game") { chosen.open(game, tab: .settings) }.disabled(!there)
        Button("Saves") { chosen.open(game, tab: .saves) }.disabled(!there)
        Button("How Does It Run?") { chosen.rating = game }.disabled(!there)
        Button("Show in Finder") { chosen.reveal(game) }
            .keyboardShortcut(shortcuts ? KeyboardShortcut("r") : nil).disabled(!there)
        Divider()
        Button(there ? "Make It Again…" : "Add Your Copy…") { chosen.choose(for: game) }.disabled(busy)
        Button("Move to Trash", role: .destructive) { chosen.remove(game) }
            .keyboardShortcut(shortcuts ? KeyboardShortcut(.delete) : nil)
            .disabled(!there || busy || chosen.running.contains(game.id))
        if game.isOwn && !there { Button("Remove from the Library") { chosen.forget(game) }.disabled(busy) }
    }
}
