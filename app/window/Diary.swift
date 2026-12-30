import Foundation

/// What check_game.py says about a copy.
struct Report: Codable, Identifiable, Equatable {
    struct Need: Codable, Hashable { let kind: String, what: String, state: String, more: String }
    struct Program: Codable, Equatable { let name: String, path: String, size: Int, machine: String, engine: String, found: [Need] }
    struct Layer: Codable, Hashable { let name: String, format: String, tool: String, how: String }
    let name: String, kind: String, verdict: String, title: String, game: String?, programs: [Program]
    var advice: [String]
    var layers: [Layer]?, steps: [String]?, tools: [String]?
    var opens: Bool? // Homeport has not tried to unpack it yet, and can
    var copy: URL?, date: Date?
    var id: String { copy?.path ?? name }

    /// For whoever looks after Homeport.
    var text: String {
        var lines = ["\(name): \(title)"] + advice
        if let layers, !layers.isEmpty {
            lines += ["", "Layers:"] + layers.map { "  \($0.name): \($0.format)\($0.tool.isEmpty ? "" : " (\($0.tool))")" }
        }
        if let tools, !tools.isEmpty { lines += ["Free tools: " + tools.joined(separator: ", ")] }
        if let steps, !steps.isEmpty {
            lines += ["", "Steps:"] + steps.enumerated().map { "  \($0.offset + 1). \($0.element)" }
        }
        for program in programs {
            lines += ["", "\(program.path) (\(program.size / 1024) KB, \(program.machine)\(program.engine.isEmpty ? "" : ", \(program.engine)"))"]
            lines += program.found.map { "  \($0.state): \($0.what)\($0.more.isEmpty ? "" : ", \($0.more)")" }
        }
        return lines.joined(separator: "\n")
    }
}

/// One game that was made, is being made or waits for its turn.
struct Job: Codable, Identifiable, Equatable {
    enum State: String, Codable { case waiting, making, done, failed, stopped }
    var id = UUID()
    var game: String?
    var title: String
    var copy: URL? // none: it is downloaded
    var state = State.waiting, date = Date(), seconds = 0.0, text = "", detail = ""
    var mac: Bool? // it failed because this Mac lacks something
    var doubted: Bool? // the check says that it would not run, and it can be made all the same
    var anyway: Bool? // the player asked for that
    var over: Bool { state != .waiting && state != .making }
}

/// What Homeport remembers between starts, in its own folder.
@MainActor final class Diary: ObservableObject {
    private struct Page: Codable { var jobs: [Job] = [], checks: [Report] = [], played: [String: Date] = [:]; var places: [String: URL]? }
    @Published private var page = Page() { didSet { if page.jobs != oldValue.jobs || page.checks != oldValue.checks || page.played != oldValue.played || page.places != oldValue.places { save() } } }
    private let file: URL

    init(_ folder: URL) {
        file = folder.appendingPathComponent("diary.json")
        guard let data = try? Data(contentsOf: file), var read = try? JSONDecoder().decode(Page.self, from: data) else { return }
        for i in read.jobs.indices where !read.jobs[i].over { // Homeport was closed on it
            read.jobs[i].state = .stopped
            read.jobs[i].text = "Homeport was closed before it was done."
        }
        page = read
    }

    var jobs: [Job] { get { page.jobs } set { page.jobs = Array(newValue.prefix(100)) } } // the newest first
    var checks: [Report] { page.checks }
    var played: [String: Date] { page.played }
    var places: [String: URL] { get { page.places ?? [:] } set { page.places = newValue } } // what each game was made from, on this Mac

    func remember(_ report: Report) { page.checks = Array(([report] + page.checks.filter { $0.id != report.id }).prefix(30)) }
    func forget(_ report: Report) { page.checks.removeAll { $0.id == report.id } }
    func play(_ id: String) { page.played[id] = Date() }

    private func save() {
        try? FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try? JSONEncoder().encode(page).write(to: file, options: .atomic)
    }
}
