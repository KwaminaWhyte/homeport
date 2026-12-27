import AppKit

/// Runs make_game.py, one game at a time, and keeps what it says for the window.
@MainActor final class Maker: ObservableObject {
    struct Trouble: Equatable { let game: String?, text: String, detail: String }

    @Published private(set) var working: String?       // the game's id, or "" until the copy has been recognised
    @Published private(set) var step = ""
    @Published private(set) var done = 0.0
    @Published var trouble: Trouble?
    @Published var unknown: Report?                    // a dropped copy of something that is not on the list
    private let library: Library
    private var process: Process?, download: URLSessionDownloadTask?, stopped = false

    private struct Line: Decodable {
        var step: String?, done: Double?, game: String?, app: String?, error: String?, detail: String?, checked: Report?
    }

    init(_ library: Library) { self.library = library }

    /// `game` is nil when the copy was dropped on the app and not on a game. Returns the game that was made.
    func make(from copy: URL, game: Game?) async -> String? {
        guard working == nil else { return nil }
        begin(game?.id ?? "", "Looking at your copy")
        defer { working = nil }
        return await build(copy, game)
    }

    func downloadAndMake(_ game: Game) async -> String? {
        guard working == nil, let from = game.download else { return nil }
        begin(game.id, "Downloading from \(from.site)")
        defer { working = nil }
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("homeport-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: folder) }
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            let copy = folder.appendingPathComponent(from.url.pathExtension == "exe" ? from.url.lastPathComponent : "\(game.id).zip")
            try await fetch(from.url, to: copy)
            step = "Looking at the download"
            return await build(copy, game)
        } catch {
            if !stopped {
                trouble = Trouble(game: game.id, text: "The download did not finish.", detail: "\(error.localizedDescription) You can also get it yourself from \(from.site) and add it here.")
            }
            return nil
        }
    }

    func stop() {
        stopped = true
        download?.cancel()
        process?.terminate()
    }

    private func begin(_ id: String, _ text: String) {
        working = id
        step = text
        done = 0
        trouble = nil
        unknown = nil
        stopped = false
    }

    private func fetch(_ url: URL, to file: URL) async throws {
        try await withCheckedThrowingContinuation { (finished: CheckedContinuation<Void, Error>) in
            let task = URLSession.shared.downloadTask(with: url) { place, answer, error in
                finished.resume(with: Result {
                    if let error { throw error }
                    guard let place, (answer as? HTTPURLResponse)?.statusCode == 200 else { throw URLError(.badServerResponse) }
                    try FileManager.default.moveItem(at: place, to: file)
                })
            }
            download = task
            task.resume()
        }
        download = nil
        if stopped { throw URLError(.cancelled) }
    }

    private func build(_ copy: URL, _ game: Game?) async -> String? {
        var made: String?, seen = game?.id, failure: Line?
        let result = await run(["make", copy.path, library.folder.path] + (game.map { ["--game", $0.id] } ?? [])) { line in
            if let id = line.game { seen = id; self.working = id }
            if let text = line.step { self.step = text }
            if let part = line.done { self.done = part }
            if line.app != nil { made = line.game }
            if line.error != nil { failure = line }
        }
        library.refresh()
        if made != nil || stopped { return made }
        if game == nil, seen == nil, FileManager.default.fileExists(atPath: copy.path) {
            step = "Looking at what it needs"
            if let report = await check(copy) {
                unknown = report
                return nil
            }
        }
        trouble = Trouble(game: seen, text: failure?.error ?? "Something went wrong while making the app.", detail: failure?.detail ?? result)
        return nil
    }

    /// What a copy is, and what it would need. Works beside a game that is being made.
    func check(_ copy: URL) async -> Report? {
        var report: Report?
        _ = await run(["check", copy.path], stoppable: false) { if let found = $0.checked { report = found } }
        report?.copy = copy
        report?.date = Date()
        return report
    }

    /// Calls `heard` for each line. Returns whatever was not one of the script's own lines.
    private func run(_ arguments: [String], stoppable: Bool = true, heard: @escaping (Line) -> Void) async -> String {
        // -B: a file of Python's own inside the app would break its signature.
        let process = Process(), pipe = Pipe()
        process.executableURL = library.parts.appendingPathComponent("python/bin/python3")
        process.arguments = ["-IB", library.parts.appendingPathComponent("make_game.py").path] + arguments
        process.environment = ["HOME": NSHomeDirectory(), "TMPDIR": NSTemporaryDirectory()]
        process.qualityOfService = .utility // a game that is being played comes first
        process.standardOutput = pipe
        process.standardError = pipe
        do { try process.run() } catch { return error.localizedDescription }
        if stoppable { self.process = process }
        var other = ""
        do {
            for try await text in pipe.fileHandleForReading.bytes.lines {
                if let line = try? JSONDecoder().decode(Line.self, from: Data(text.utf8)) { heard(line) } else { other += text + "\n" }
            }
        } catch { other += error.localizedDescription }
        if stoppable { self.process = nil }
        return String(other.suffix(1500))
    }
}
