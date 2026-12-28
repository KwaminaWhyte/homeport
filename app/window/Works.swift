import Foundation

/// Makes games one after the other, and writes down how each went.
@MainActor final class Works: ObservableObject {
    let library: Library, maker: Maker, diary: Diary
    var made: (String) -> Void = { _ in }
    @Published private(set) var current: UUID?
    private var skipping = false

    init(_ library: Library, _ maker: Maker, _ diary: Diary) {
        self.library = library
        self.maker = maker
        self.diary = diary
    }

    var waiting: [Job] { diary.jobs.filter { $0.state == .waiting }.reversed() } // the next one first
    /// Being made, or waiting to be.
    func has(_ game: String) -> Bool { diary.jobs.contains { !$0.over && $0.game == game } }

    /// No copy: the game is downloaded. No game: it is recognised by its copy.
    @discardableResult func add(_ copy: URL?, game: Game?) -> Job? {
        if let game, has(game.id) { return nil }
        let job = Job(game: game?.id, title: game?.title ?? copy?.lastPathComponent ?? "", copy: copy)
        diary.jobs.insert(job, at: 0)
        next()
        return job
    }

    func again(_ job: Job) {
        let game = library.games.first { $0.id == job.game }
        if job.copy != nil || game?.download != nil { add(job.copy, game: game) }
    }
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
            let id = if let copy = job.copy { await maker.make(from: copy, game: game) } else if let game { await maker.downloadAndMake(game) } else { String?.none }
            let known = library.games.first { $0.id == id ?? maker.trouble?.game }
            change(job.id) {
                $0.seconds = Date().timeIntervalSince(started)
                if let known { $0.game = known.id; $0.title = known.title }
                if id != nil { $0.state = .done; $0.detail = maker.diagnostics } else if let trouble = maker.trouble { ($0.state, $0.text, $0.detail, $0.mac) = (.failed, trouble.text, trouble.detail, trouble.mac ? true : nil) }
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
