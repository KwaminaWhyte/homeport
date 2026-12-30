import Foundation

/// What a game has written: files that are new or differ from the ones in its app. A game runs from its own copy of its files in
/// Application Support/<game>/game, and keeps its registry and .ini files beside that.
struct Saves: Sendable {
    struct File: Identifiable, Hashable, Sendable { let path: String, size: Int, date: Date; var id: String { path } }
    struct Backup: Identifiable, Hashable, Sendable { let folder: URL, date: Date, note: String, files: Int, size: Int; var id: URL { folder } }
    enum Trouble: LocalizedError {
        case noGame
        var errorDescription: String? { "Add the game first, then put its saves back." }
    }
    private struct About: Codable { let date: Date, note: String }

    let place: URL, original: URL?, kept: URL
    init(_ id: String, app: URL?, support: URL) {
        place = support.appendingPathComponent(id)
        original = app?.appendingPathComponent("Contents/Resources/game")
        kept = support.appendingPathComponent("Homeport/Saves/\(id)")
    }

    private var disk: FileManager { .default }

    /// By their paths in the folder, however it is reached.
    private func all(_ folder: URL) -> [File] {
        let keys: Set<URLResourceKey> = [.isRegularFileKey, .fileSizeKey, .contentModificationDateKey]
        return (disk.enumerator(atPath: folder.path)?.compactMap { $0 as? String } ?? []).compactMap { path in
            guard !path.hasSuffix(".DS_Store"), let info = try? folder.appendingPathComponent(path).resourceValues(forKeys: keys), info.isRegularFile == true else { return nil }
            return File(path: path, size: info.fileSize ?? 0, date: info.contentModificationDate ?? .distantPast)
        }
    }

    /// The newest first. May take a while for a large game, so not on the main thread.
    func files() -> [File] {
        guard original != nil || !disk.fileExists(atPath: place.appendingPathComponent("game").path) else { return [] } // nothing to compare with
        return all(place).filter { file in
            if !file.path.hasPrefix("game/") { return !file.path.hasPrefix("game-") && file.path != ".homeport-game.json" && !["kit-settings.txt", "kit-log.txt", "kit-played.txt", "kit-last.txt"].contains(file.path) && !file.path.contains(".dxvk.") && !file.path.hasPrefix("pipelines-12.bin") } // the last two are shaders, which are made again
            guard let before = original?.appendingPathComponent(String(file.path.dropFirst(5))),
                  let old = try? before.resourceValues(forKeys: [.fileSizeKey, .contentModificationDateKey]), let size = old.fileSize else { return true }
            if size != file.size { return true }
            if old.contentModificationDate == file.date || size > 64 << 20 { return false }
            return !disk.contentsEqual(atPath: before.path, andPath: place.appendingPathComponent(file.path).path)
        }.sorted { $0.date > $1.date }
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
            for file in now { try copy(place.appendingPathComponent(file.path), unfinished.appendingPathComponent("files/\(file.path)")) }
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
            let here = place.appendingPathComponent(file.path)
            if file.path.hasPrefix("game/"), let before = original?.appendingPathComponent(String(file.path.dropFirst(5))), disk.fileExists(atPath: before.path) {
                try copy(before, here)
            } else { try disk.removeItem(at: here) }
        }
    }

    /// What is there now is kept first, so this can be undone too.
    func restore(_ backup: Backup) throws {
        let game = place.appendingPathComponent("game")
        if !disk.fileExists(atPath: game.path) { // a half filled folder would pass for the whole game
            guard let original, disk.fileExists(atPath: original.path) else { throw Trouble.noGame }
            try copy(original, game)
        }
        try startAgain("Before going back")
        let from = backup.folder.appendingPathComponent("files")
        for file in all(from) { try copy(from.appendingPathComponent(file.path), place.appendingPathComponent(file.path)) }
    }
}
