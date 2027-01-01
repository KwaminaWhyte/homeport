import AppKit
import CryptoKit
import Darwin

/// Runs make_game.py, one game at a time, and keeps what it says for the window.
@MainActor final class Maker: ObservableObject {
    /// `mac`: something that Homeport needs of this Mac is missing, so another copy of the game would not help.
    /// `anyway`: the check says that the game would not run, and the player may have it made all the same.
    struct Trouble: Equatable { let game: String?, text: String, detail: String; var mac = false, anyway = false }

    enum DownloadProblem: LocalizedError {
        case checksum(expected: String, actual: String, site: String)
        var errorDescription: String? {
            switch self {
            case .checksum(let expected, let actual, let site):
                return "The file did not match the recipe's SHA-256. Expected \(expected), got \(actual). Get it again from \(site)."
            }
        }
    }

    @Published private(set) var working: String?       // the game's id, or "" until the copy has been recognised
    @Published private(set) var step = ""
    @Published private(set) var done = 0.0
    @Published var trouble: Trouble?
    @Published var unknown: Report?                    // a dropped copy with no game in it that could be made
    /// What a package asks the player to agree to. The maker waits for `answer`.
    struct Terms: Decodable, Equatable, Identifiable { let id, name, text: String }
    @Published private(set) var terms: Terms?
    @Published private(set) var diagnostics = ""       // converter report, untranslated code and preview warnings
    private let library: Library
    private var process: Process?, answers: FileHandle?, download: URLSessionDownloadTask?, stopped = false, downloadFolder: URL?
    /// Replaces the network download in tests, so checksum handling can be checked without a network.
    var fetcher: ((URL, URL) async throws -> Void)?

    private struct Line: Decodable {
        var step: String?, done: Double?, game: String?, app: String?, error: String?, detail: String?, checked: Report?
        var mac: Bool?, anyway: Bool?, report: String?, untranslated: [String]?, warning: String?, peeled: [String]?, terms: Terms?
    }

    init(_ library: Library) { self.library = library }

    /// `game` is nil when the copy was dropped on the app and not on a game. Returns the game that was made.
    func make(from copy: URL, game: Game?, anyway: Bool = false) async -> String? {
        guard working == nil else { return nil }
        begin(game?.id ?? "", "Looking at your copy")
        defer { working = nil }
        return await build(copy, game, anyway)
    }

    func downloadAndMake(_ game: Game, anyway: Bool = false) async -> String? {
        guard working == nil, let from = game.download else { return nil }
        begin(game.id, "Downloading from \(from.site)")
        defer { working = nil }
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("homeport-\(UUID().uuidString)")
        downloadFolder = folder
        defer {
            try? FileManager.default.removeItem(at: folder)
            if downloadFolder == folder { downloadFolder = nil }
        }
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            let copy = folder.appendingPathComponent(Self.downloadName(from.url, id: game.id))
            if let fetcher { try await fetcher(from.url, copy) } else { try await fetch(from.url, to: copy) }
            if let expected = from.sha256, !expected.isEmpty {
                try Self.verify(copy, expected: expected, site: from.site)
            }
            step = "Looking at the download"
            return await build(copy, game, anyway)
        } catch {
            if !stopped {
                let checksum = error is DownloadProblem
                trouble = Trouble(game: game.id, text: checksum ? "The download was not the right file." : "The download did not finish.",
                                  detail: "\(error.localizedDescription) You can also get it yourself from \(from.site) and add it here.")
            }
            return nil
        }
    }

    /// The URL's own extension says what kind of file it is; only a bare URL falls back to .zip.
    static func downloadName(_ url: URL, id: String) -> String {
        let last = url.lastPathComponent, lower = last.lowercased()
        if lower.hasSuffix(".exe") { return last }
        if lower.hasSuffix(".tar.gz") { return "\(id).tar.gz" }
        let ext = url.pathExtension.lowercased()
        return ext.isEmpty ? "\(id).zip" : "\(id).\(ext)"
    }

    /// Checks a downloaded file against the recipe's SHA-256. A mismatch throws DownloadProblem.checksum.
    static func verify(_ file: URL, expected: String, site: String) throws {
        let actual = try digest(of: file)
        guard actual.caseInsensitiveCompare(expected) == .orderedSame else {
            throw DownloadProblem.checksum(expected: expected, actual: actual, site: site)
        }
    }

    nonisolated static func digest(of url: URL) throws -> String {
        var hasher = SHA256()
        let handle = try FileHandle(forReadingFrom: url)
        defer { try? handle.close() }
        while true {
            let data = try handle.read(upToCount: 1 << 20) ?? Data()
            if data.isEmpty { break }
            hasher.update(data: data)
        }
        return hasher.finalize().map { String(format: "%02x", $0) }.joined()
    }

    func stop() {
        stopped = true
        download?.cancel()
        if let folder = downloadFolder {
            try? FileManager.default.removeItem(at: folder)
            downloadFolder = nil
        }
        guard let process else { return }
        let pid = process.processIdentifier
        // make_game.py makes itself a process group leader, so its compilers and children are stopped too.
        Darwin.kill(-pid, SIGTERM)
        process.terminate()
        Task.detached {
            try? await Task.sleep(nanoseconds: 1_500_000_000)
            if Darwin.kill(-pid, 0) == 0 { Darwin.kill(-pid, SIGKILL) }
        }
    }

    /// Only what the player clicked is sent. Without it nothing in the package is opened.
    func answer(_ agreed: Bool) {
        guard let asked = terms else { return }
        terms = nil
        guard agreed else { return stop() }
        try? answers?.write(contentsOf: Data("agreed \(asked.id)\n".utf8))
    }

    private func begin(_ id: String, _ text: String) {
        working = id
        step = text
        done = 0
        trouble = nil
        unknown = nil
        diagnostics = ""
        stopped = false
    }

    private func note(_ text: String) {
        diagnostics = diagnostics.isEmpty ? text : diagnostics + "\n" + text
    }

    private func fetch(_ url: URL, to file: URL) async throws {
        defer { download = nil }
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
        if stopped { throw URLError(.cancelled) }
    }

    private func build(_ copy: URL, _ game: Game?, _ anyway: Bool) async -> String? {
        var made: String?, seen = game?.id, failure: Line?, embedded: Report?
        let result = await run(["make", copy.path, library.folder.path] + (game.map { ["--game", $0.id] } ?? []) + ["--support", library.support.path] + (library.keepsUnpacked ? ["--keep", library.unpacked.path] : []) + (anyway ? ["--anyway"] : [])) { line in
            if let id = line.game {
                seen = id
                if !self.library.games.contains(where: { $0.id == id }) { self.library.refresh() } // a new one, which has just been written down
                self.working = id
            }
            if let text = line.step { self.step = text }
            if let asked = line.terms, !self.stopped { self.terms = asked }
            if let part = line.done { self.done = part }
            if line.app != nil { made = line.game }
            if line.error != nil { failure = line }
            if let report = line.checked { embedded = report }
            if let report = line.report, !report.isEmpty { self.note("Converter report: \(report)") }
            if let lines = line.untranslated, !lines.isEmpty { self.note("Instructions not translated:\n" + lines.joined(separator: "\n")) }
            if let layers = line.peeled, !layers.isEmpty { self.note("Unpacked, without running anything:\n" + layers.joined(separator: "\n")) }
            if let warning = line.warning, !warning.isEmpty { self.note(warning) }
        }
        terms = nil
        library.refresh()
        if made != nil || stopped { return made }
        if game == nil, seen == nil, FileManager.default.fileExists(atPath: copy.path) {
            if var report = embedded { // made while the unpacked copy still existed
                report.copy = copy
                report.date = Date()
                unknown = report
                return nil
            }
            step = "Looking at what it needs"
            if var report = await check(copy) {
                if report.opens == true { report.opens = nil; report.advice.removeFirst() } // that was tried just now
                unknown = report
                return nil
            }
        }
        let detail = [failure?.detail ?? result, diagnostics].filter { !$0.isEmpty }.joined(separator: "\n\n")
        trouble = Trouble(game: seen, text: failure?.error ?? "Something went wrong while making the app.", detail: detail, mac: failure?.mac == true || (failure == nil && !MacCheck.missingParts(library.parts).isEmpty), anyway: failure?.anyway == true)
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

    /// What make_game.py gets. Whoever starts Homeport with a variable of ours means it, so that goes before the player's settings.
    static func environment(_ workload: Workload, own: [String: String] = ProcessInfo.processInfo.environment) -> [String: String] {
        var given = ["HOME": NSHomeDirectory(), "TMPDIR": NSTemporaryDirectory(), "HOMEPORT_PROCESS_GROUP": "1"].merging(workload.environment) { $1 }
        for (key, value) in own where ["HOMEPORT_TOOLS", "HOMEPORT_PEEL_TOOLS"].contains(key) || key.hasPrefix("HOMEPORT_TOOL_") || [Workload.memoryName, Workload.jobsName].contains(key) && !value.isEmpty {
            given[key] = value
        }
        return given
    }

    /// Calls `heard` for each line. Returns whatever was not one of the script's own lines.
    private func run(_ arguments: [String], stoppable: Bool = true, heard: @escaping (Line) -> Void) async -> String {
        // -B: a file of Python's own inside the app would break its signature.
        let process = Process(), pipe = Pipe()
        process.executableURL = library.parts.appendingPathComponent("python/bin/python3")
        process.arguments = ["-IB", library.parts.appendingPathComponent("make_game.py").path] + arguments
        process.environment = Self.environment(library.workload)
        process.qualityOfService = .utility // a game that is being played comes first
        process.standardOutput = pipe
        process.standardError = pipe
        let questions = Pipe()
        _ = fcntl(questions.fileHandleForWriting.fileDescriptor, F_SETNOSIGPIPE, 1) // it may be gone when the player answers
        process.standardInput = questions
        do { try process.run() } catch { return error.localizedDescription }
        if stoppable { self.process = process; answers = questions.fileHandleForWriting } else { try? questions.fileHandleForWriting.close() }
        var other = ""
        do {
            for try await text in pipe.fileHandleForReading.bytes.lines {
                if let line = try? JSONDecoder().decode(Line.self, from: Data(text.utf8)) { heard(line) } else { other += text + "\n" }
            }
        } catch { other += error.localizedDescription }
        process.waitUntilExit()
        if stoppable, self.process === process { self.process = nil; answers = nil }
        return String(other.suffix(1500))
    }
}
