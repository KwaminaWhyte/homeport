import Foundation

/// What a game keeps outside its own folder: in Documents, or beside it in Application Support, where Windows has AppData. The game itself
/// writes down where: see kit/src/platform/posix/places.c. A path in here begins with "~/", as the player's home folder does.
struct SavePlaces: Sendable {
    /// Folders that hold those of many programs, the longer name first.
    private static let shared = ["Documents/My Games/", "Documents/", "Saved Games/", "Library/Application Support/"]
    private static let list = "kit-places.txt"
    let home: URL?
    /// The ones that are all this game's. A company's folder with the game's in it may have another game's too.
    let whole: [String]
    private let place: URL, support: URL, folders: [String], files: [String] // from the home folder on

    init(_ place: URL, _ support: URL) {
        (self.place, self.support) = (place, support)
        home = Self.home(support)
        var folders: [String] = [], files: [String] = []
        for line in ((try? String(contentsOf: place.appendingPathComponent(Self.list), encoding: .utf8)) ?? "").split(separator: "\n") {
            let part = line.split(separator: "\t").map(String.init)
            guard part.count == 2, let rest = Self.rest(part[1]) else { continue }
            if part[0] == "folder", rest.count < 3 { folders.append(part[1]) } else if part[0] == "file" { files.append(part[1]) }
        }
        (self.folders, self.files) = (folders, files)
        var seen: Set<String> = []
        whole = folders.filter { folder in
            !folders.contains { Self.has(folder, $0) } && Self.mayHold(folder, place, support) && seen.insert(folder.lowercased()).inserted
        }
    }
    static func home(_ support: URL) -> URL? {
        support.path.hasSuffix("/Library/Application Support") ? support.deletingLastPathComponent().deletingLastPathComponent() : nil
    }

    /// The names after a shared folder. Nil for any other place, and for a path that leads out of it.
    private static func rest(_ path: String) -> [String]? {
        guard Copies.inside(path), let root = shared.first(where: { path.lowercased().hasPrefix($0.lowercased()) }) else { return nil }
        return path.dropFirst(root.count).split(separator: "/").map(String.init)
    }
    private static func has(_ folder: String, _ path: String) -> Bool { path.lowercased().hasPrefix(folder.lowercased() + "/") }

    /// Not Homeport's own, not another converted game's and not one of the system's.
    private static func mayHold(_ path: String, _ place: URL, _ support: URL) -> Bool {
        guard path.lowercased().hasPrefix("library/"), let first = rest(path)?.first else { return true }
        return first.lowercased() != "homeport" && first.lowercased() != place.lastPathComponent.lowercased() && !first.lowercased().hasPrefix("com.apple.")
            && !FileManager.default.fileExists(atPath: support.appendingPathComponent("\(first)/.homeport-game.json").path)
    }

    /// Single files count where the game was at home: right in a shared folder, or in one that it asked for.
    func holds(_ path: String) -> Bool {
        guard let rest = Self.rest(path), Self.mayHold(path, place, support) else { return false }
        if whole.contains(where: { Self.has($0, path) }) { return true }
        return files.contains { $0.lowercased() == path.lowercased() } && (rest.count == 1 || folders.contains { Self.has($0, path) })
    }

    /// Every file, from the home folder on.
    func all() -> [String] {
        guard let home else { return [] }
        let disk = FileManager.default, top = home.resolvingSymlinksInPath().path + "/"
        var found: [String] = []
        for folder in whole {
            let at = home.appendingPathComponent(folder)
            guard at.resolvingSymlinksInPath().path.hasPrefix(top) else { continue }
            found += (disk.enumerator(atPath: at.path)?.compactMap { $0 as? String } ?? []).filter { !Self.logs.contains($0) }.map { "\(folder)/\($0)" }
        }
        return found + files.filter { file in holds(file) && !whole.contains { Self.has($0, file) } }
    }
    /// What Unity writes on every start.
    private static let logs: Set<String> = ["Player.log", "Player-prev.log", "output_log.txt"]

    /// Whether files may be put back there: only where this game was, or where nothing is yet. A copy could name another program's folder.
    func mayPut(_ path: String) -> Bool {
        guard home != nil, let rest = Self.rest(path), Self.mayHold(path, place, support) else { return false }
        return holds(path) || !FileManager.default.fileExists(atPath: home!.appendingPathComponent(Self.top(path, rest)).path)
    }
    private static func top(_ path: String, _ rest: [String]) -> String {
        rest.count < 3 ? (rest.count == 1 ? path : (path as NSString).deletingLastPathComponent) : path.split(separator: "/").dropLast(rest.count - 2).joined(separator: "/")
    }

    /// So that what was put back is found, also before the game is played.
    func remember(_ paths: [String]) throws {
        var lines: [String] = []
        for path in paths where !holds(path) {
            guard let rest = Self.rest(path) else { continue }
            let line = rest.count == 1 ? "file\t\(path)" : "folder\t\(Self.top(path, rest))"
            if !lines.contains(line) { lines.append(line) }
        }
        guard !lines.isEmpty else { return }
        let file = place.appendingPathComponent(Self.list), before = (try? String(contentsOf: file, encoding: .utf8)) ?? ""
        try Data((before + lines.joined(separator: "\n") + "\n").utf8).write(to: file, options: .atomic)
    }
}
