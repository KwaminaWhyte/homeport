import Foundation

/// Makes games one after the other, and writes down how each went.
@MainActor final class Works: ObservableObject {
    let library: Library, maker: Maker, diary: Diary
    var made: (String) -> Void = { _ in }
    @Published private(set) var current: UUID?
    private var skipping = false
    var isOpen: (String) -> Bool = Library.isOpen

    init(_ library: Library, _ maker: Maker, _ diary: Diary) {
        self.library = library
        self.maker = maker
        self.diary = diary
    }

    var waiting: [Job] { diary.jobs.filter { $0.state == .waiting }.reversed() } // the next one first
    /// Being made, or waiting to be.
    func has(_ game: String) -> Bool { diary.jobs.contains { !$0.over && $0.game == game } }

    /// No copy: the game is downloaded. No game: it is recognised by its copy.
    @discardableResult func add(_ copy: URL?, game: Game?, anyway: Bool = false) -> Job? {
        if let game, has(game.id) { return nil }
        var job = Job(game: game?.id, title: game?.title ?? copy?.lastPathComponent ?? "", copy: copy)
        if anyway { job.anyway = true }
        diary.jobs.insert(job, at: 0)
        next()
        return job
    }

    /// A game that the check doubts is made all the same: the button says so.
    @discardableResult func again(_ job: Job) -> Job? {
        let game = library.games.first { $0.id == job.game }
        return job.copy != nil || game?.download != nil ? add(job.copy, game: game, anyway: job.doubted == true || job.anyway == true) : nil
    }
    /// The last try of a game, if the check stopped it and the player may go on.
    func doubted(_ game: String) -> Job? { diary.jobs.first { $0.over && $0.game == game }.flatMap { $0.doubted == true && canRepeat($0) ? $0 : nil } }
    func canRepeat(_ job: Job) -> Bool {
        guard job.over, job.state != .done, job.game.map({ !has($0) }) ?? true else { return false }
        return job.copy.map { FileManager.default.fileExists(atPath: $0.path) } ?? (library.games.first { $0.id == job.game }?.download != nil)
    }

    func stop(_ job: Job) {
        if job.id == current { maker.stop() } else { change(job.id) { $0.state = .stopped; $0.text = "Taken out of the queue." } }
    }
    func forget(_ job: Job) { if job.over { diary.jobs.removeAll { $0.id == job.id } } }
    func clear() { diary.jobs.removeAll(where: \.over) }

    private func change(_ id: UUID, _ what: (inout Job) -> Void) {
        if let i = diary.jobs.firstIndex(where: { $0.id == id }) { what(&diary.jobs[i]) }
    }

    private func next() {
        guard current == nil, let job = waiting.first else { return }
        current = job.id
        change(job.id) { $0.state = .making; $0.date = Date() }
        Task {
            let started = Date(), game = library.games.first { $0.id == job.game }
            let there = game.map { library.apps[$0.id] != nil } == true // then it is made once more, and must not be lost
            if there, let game, let why = await ready(game, job.copy) {
                maker.trouble = .init(game: game.id, text: why.text, detail: "\(Self.kept) \(why.detail)")
                change(job.id) { ($0.state, $0.text, $0.detail) = (.failed, why.text, maker.trouble!.detail) }
                current = nil
                return next()
            }
            let id = if let copy = job.copy { await maker.make(from: copy, game: game, anyway: job.anyway == true) } else if let game { await maker.downloadAndMake(game, anyway: job.anyway == true) } else { String?.none }
            if let id, let copy = job.copy { diary.places[id] = copy }
            if there, id == nil, let trouble = maker.trouble {
                maker.trouble = .init(game: trouble.game, text: trouble.text, detail: "\(Self.kept)\n\(trouble.detail)", mac: trouble.mac, anyway: trouble.anyway)
            }
            let known = library.games.first { $0.id == id ?? maker.trouble?.game }
            change(job.id) {
                $0.seconds = Date().timeIntervalSince(started)
                if let known { $0.game = known.id; $0.title = known.title }
                if id != nil { $0.state = .done; $0.detail = maker.diagnostics } else if let trouble = maker.trouble { ($0.state, $0.text, $0.detail, $0.mac, $0.doubted) = (.failed, trouble.text, trouble.detail, trouble.mac ? true : nil, trouble.anyway ? true : nil) }
                else if let unknown = maker.unknown { ($0.state, $0.text, $0.detail) = (.failed, unknown.title, unknown.text) }
                else { ($0.state, $0.text) = (.stopped, "Stopped. Nothing was changed.") }
            }
            if let report = maker.unknown { diary.remember(report) }
            current = nil
            if let id { made(id) }
            next()
        }
    }
}
