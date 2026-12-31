import Foundation

/// What a game has written: files that are new or differ from the ones in its app. A game runs from its own copy of its files in
/// Application Support/<game>/game, and keeps its registry and .ini files beside that. What it saves in other places begins with "~/".
struct Saves: Sendable {
    struct File: Identifiable, Hashable, Sendable { let path: String, size: Int, date: Date; var id: String { path } }
    struct Backup: Identifiable, Hashable, Sendable { let folder: URL, date: Date, note: String, files: Int, size: Int; var id: URL { folder } }
    enum Trouble: LocalizedError {
        case noGame, elsewhere(String)
        var errorDescription: String? {
            switch self {
            case .noGame: "Add the game first, then put its saves back."
            case .elsewhere(let folder): "This copy has files for the folder \(folder), which this game has not used on this Mac. Play it once, then go back to the copy."
            }
        }
    }
    private struct About: Codable { let date: Date, note: String }

    let place: URL, original: URL?, kept: URL
    private let support: URL
    private static let outside = "~/"
    init(_ id: String, app: URL?, support: URL) {
        place = support.appendingPathComponent(id)
        original = app?.appendingPathComponent("Contents/Resources/game")
        self.support = support
        kept = support.appendingPathComponent("Homeport/Saves/\(id)")
    }

    private var disk: FileManager { .default }

    /// What the game keeps elsewhere, by the list that it writes. It may have grown since the last look.
    var places: SavePlaces { SavePlaces(place, support) }
    /// Where a file is.
    func url(_ path: String) -> URL {
        if path.hasPrefix(Self.outside), let home = SavePlaces.home(support) { return home.appendingPathComponent(String(path.dropFirst(Self.outside.count))) }
        return place.appendingPathComponent(path)
    }
    /// How a player knows it.
    static func shown(_ path: String) -> String {
        for start in ["game/", "~/Library/Application Support/", outside] where path.hasPrefix(start) { return String(path.dropFirst(start.count)) }
        return path
    }

    /// The folders to show in the Finder: only ones with something in them.
    func shown() -> [URL] {
        let disk = FileManager.default, there = places
        return ([place] + (there.home.map { home in there.whole.map { home.appendingPathComponent($0) } } ?? [])).filter { disk.fileExists(atPath: $0.path) }
    }

    private func file(_ path: String, _ at: URL) -> File? {
        guard !path.hasSuffix(".DS_Store"), let info = try? at.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey, .contentModificationDateKey]), info.isRegularFile == true else { return nil }
        return File(path: path, size: info.fileSize ?? 0, date: info.contentModificationDate ?? .distantPast)
    }
    /// By their paths in the folder, however it is reached.
    private func all(_ folder: URL) -> [File] {
        (disk.enumerator(atPath: folder.path)?.compactMap { $0 as? String } ?? []).compactMap { file($0, folder.appendingPathComponent($0)) }
    }

    /// The newest first. May take a while for a large game, so not on the main thread.
    func files() -> [File] {
        guard original != nil || !disk.fileExists(atPath: place.appendingPathComponent("game").path) else { return [] } // nothing to compare with
        let places = places, other = places.all().compactMap { path in places.home.flatMap { file(Self.outside + path, $0.appendingPathComponent(path)) } }
        return (all(place).filter { file in
            if !file.path.hasPrefix("game/") { return !file.path.hasPrefix("game-") && !file.path.hasPrefix("not converted/") && file.path != ".homeport-game.json" && !["kit-settings.txt", "kit-log.txt", "kit-played.txt", "kit-last.txt", "kit-places.txt"].contains(file.path) && !file.path.contains(".dxvk.") && !file.path.hasPrefix("pipelines-12.bin") } // the last two are shaders, which are made again
            guard let before = original?.appendingPathComponent(String(file.path.dropFirst(5))),
                  let old = try? before.resourceValues(forKeys: [.fileSizeKey, .contentModificationDateKey]), let size = old.fileSize else { return true }
            if size != file.size { return true }
            if old.contentModificationDate == file.date || size > 64 << 20 { return false }
            return !disk.contentsEqual(atPath: before.path, andPath: place.appendingPathComponent(file.path).path)
        } + other).sorted { $0.date > $1.date }
    }

    func backups() -> [Backup] {
        ((try? disk.contentsOfDirectory(at: kept, includingPropertiesForKeys: nil)) ?? []).compactMap { folder in
            guard !folder.lastPathComponent.hasPrefix("."), let data = try? Data(contentsOf: folder.appendingPathComponent("about.json")), let about = try? JSONDecoder().decode(About.self, from: data) else { return nil }
            let inside = all(folder.appendingPathComponent("files"))
            return Backup(folder: folder, date: about.date, note: about.note, files: inside.count, size: inside.reduce(0) { $0 + $1.size })
        }.sorted { $0.date > $1.date }
    }

    private func copy(_ from: URL, _ to: URL) throws {
        try disk.createDirectory(at: to.deletingLastPathComponent(), withIntermediateDirectories: true)
        if disk.fileExists(atPath: to.path) { try disk.removeItem(at: to) }
        try disk.copyItem(at: from, to: to)
    }

    /// Whole or not at all: it gets its name when everything is in it. Nil when there is nothing to keep.
    @discardableResult func backUp(_ note: String = "") throws -> Backup? {
        let now = files()
        guard !now.isEmpty else { return nil }
        let unfinished = kept.appendingPathComponent(".unfinished-\(UUID().uuidString)"), date = Date()
        do {
            for file in now { try copy(url(file.path), unfinished.appendingPathComponent("files/\(file.path)")) }
            try JSONEncoder().encode(About(date: date, note: note)).write(to: unfinished.appendingPathComponent("about.json"))
            let names = DateFormatter()
            names.locale = Locale(identifier: "en_US_POSIX")
            names.dateFormat = "yyyy-MM-dd HH.mm.ss"
            var folder = kept.appendingPathComponent(names.string(from: date)), n = 1
            while disk.fileExists(atPath: folder.path) {
                n += 1
                folder = kept.appendingPathComponent("\(names.string(from: date)) (\(n))")
            }
            try disk.moveItem(at: unfinished, to: folder)
            return Backup(folder: folder, date: date, note: note, files: now.count, size: now.reduce(0) { $0 + $1.size })
        } catch {
            try? disk.removeItem(at: unfinished)
            throw error
        }
    }

    /// As if the game was never played. What was there is kept first.
    func startAgain(_ note: String = "Before starting again") throws {
        try backUp(note)
        for file in files() {
            let here = url(file.path)
            if file.path.hasPrefix("game/"), let before = original?.appendingPathComponent(String(file.path.dropFirst(5))), disk.fileExists(atPath: before.path) {
                try copy(before, here)
            } else { try disk.removeItem(at: here) }
        }
    }

    /// What is there now is kept first, so this can be undone too.
    func restore(_ backup: Backup) throws {
        let from = backup.folder.appendingPathComponent("files"), files = all(from), places = places
        let other = files.filter { $0.path.hasPrefix(Self.outside) }.map { String($0.path.dropFirst(Self.outside.count)) }
        if let strange = other.first(where: { !places.mayPut($0) }) { throw Trouble.elsewhere(Self.shown((Self.outside + strange as NSString).deletingLastPathComponent)) }
        let game = place.appendingPathComponent("game")
        if !disk.fileExists(atPath: game.path) { // a half filled folder would pass for the whole game
            guard let original, disk.fileExists(atPath: original.path) else { throw Trouble.noGame }
            try copy(original, game)
        }
        try startAgain("Before going back")
        for file in files { try copy(from.appendingPathComponent(file.path), url(file.path)) }
        try places.remember(other)
    }
}
