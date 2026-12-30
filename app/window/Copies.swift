import AppKit
import Combine

/// Copies of one game's saves in a folder that the player picked: another disk, or one that iCloud Drive or the like takes elsewhere.
/// Each is a folder with the files and, written last, a list of them. Without a whole list it is no copy: it is never offered, never
/// counted, and never a reason to remove an older one. Such folders change behind Homeport's back, so all is checked before use.
struct Copies: Sendable {
    static let most = 20
    struct Item: Codable, Hashable, Sendable { let path: String, size: Int, date: Date, sha256: String }
    struct List: Codable, Sendable { var homeport = 1; let game: String, date: Date, files: [Item] }
    struct Copy: Identifiable, Equatable, Sendable {
        let folder: URL, date: Date, files: [Item]
        var size: Int { files.reduce(0) { $0 + $1.size } }
        var id: URL { folder }
    }
    enum Trouble: LocalizedError, Equatable {
        case gone(String), readOnly(String), full(String), lacking(String), damaged(String), other(String)
        var errorDescription: String? {
            switch self {
            case .gone(let folder): "The folder “\(folder)” is not there. If it is on another disk, connect it, or choose another folder."
            case .readOnly(let folder): "Homeport may not write in “\(folder)”. Choose another folder."
            case .full(let folder): "There is no room left in “\(folder)”. Nothing was copied, and the older copies are still there."
            case .lacking(let file): "This copy is not whole: “\(file)” is not there or cannot be read. If the folder is in iCloud Drive, connect to the internet and download the copy in Finder. Your present saves were not touched."
            case .damaged(let file): "This copy is not whole: “\(file)” is not as it was saved. Your present saves were not touched. Try another copy."
            case .other(let why): why
            }
        }
    }

    let game: String, saves: Saves, picked: URL
    /// Homeport writes only in here.
    var place: URL { picked.appendingPathComponent("Homeport Saves").appendingPathComponent(game) }
    private static let list = "homeport-copy.json"
    private var disk: FileManager { .default }

    // -- What is there

    private func read(_ folder: URL) -> Copy? {
        guard let data = try? Data(contentsOf: folder.appendingPathComponent(Self.list)), let list = try? JSONDecoder().decode(List.self, from: data),
              list.homeport == 1, list.game == game, !list.files.isEmpty, list.files.allSatisfy({ Self.inside($0.path) }) else { return nil }
        return Copy(folder: folder, date: list.date, files: list.files)
    }
    /// A list from a shared folder could name anything.
    static func inside(_ path: String) -> Bool { !path.isEmpty && !path.hasPrefix("/") && !path.split(separator: "/", omittingEmptySubsequences: false).contains { $0.isEmpty || $0 == "." || $0 == ".." } }
    private func file(_ item: Item, _ copy: Copy) -> URL { copy.folder.appendingPathComponent("files/\(item.path)") }

    private func size(_ file: URL) -> Int? {
        guard let info = try? disk.attributesOfItem(atPath: file.path), info[.type] as? FileAttributeType == .typeRegular else { return nil }
        return info[.size] as? Int
    }

    /// The whole ones, the newest first, and how many are not whole. Only sizes are looked at here: reading would fetch every file.
    func all() -> (whole: [Copy], broken: Int) {
        let folders = ((try? disk.contentsOfDirectory(at: place, includingPropertiesForKeys: nil)) ?? []).filter { !$0.lastPathComponent.hasPrefix(".") && $0.hasDirectoryPath }
        let whole = folders.compactMap(read).filter { copy in copy.files.allSatisfy { size(file($0, copy)) == $0.size } }
        return (whole.sorted { $0.date > $1.date }, folders.count - whole.count)
    }

    // -- Making one

    /// Nil when there is nothing to copy, or nothing that the newest copy does not have already.
    @discardableResult func make() throws -> Copy? {
        do {
            try there()
            let now = saves.files().sorted { $0.path < $1.path }
            guard !now.isEmpty else { return nil }
            if let last = all().whole.first, last.files.count == now.count,
               zip(last.files, now).allSatisfy({ $0.path == $1.path && $0.size == $1.size && abs($0.date.timeIntervalSince($1.date)) < 0.001 }) { return nil }
            let made = try write(now)
            tidy(made)
            return made
        } catch { throw words(error) }
    }

    private func write(_ now: [Saves.File]) throws -> Copy {
        try disk.createDirectory(at: place, withIntermediateDirectories: true)
        let unfinished = place.appendingPathComponent(".unfinished-\(UUID().uuidString)"), date = Date()
        do {
            var items: [Item] = []
            for one in now {
                let to = unfinished.appendingPathComponent("files/\(one.path)")
                try disk.createDirectory(at: to.deletingLastPathComponent(), withIntermediateDirectories: true)
                try disk.copyItem(at: saves.place.appendingPathComponent(one.path), to: to)
                try flush(to)
                items.append(Item(path: one.path, size: size(to) ?? -1, date: one.date, sha256: try Maker.digest(of: to)))
            }
            let end = unfinished.appendingPathComponent(Self.list)
            try JSONEncoder().encode(List(game: game, date: date, files: items)).write(to: end)
            try flush(end)
            let names = DateFormatter()
            names.locale = Locale(identifier: "en_US_POSIX")
            names.dateFormat = "yyyy-MM-dd HH.mm.ss"
            var folder = place.appendingPathComponent(names.string(from: date)), n = 1
            while disk.fileExists(atPath: folder.path) {
                n += 1
                folder = place.appendingPathComponent("\(names.string(from: date)) (\(n))")
            }
            try disk.moveItem(at: unfinished, to: folder)
            return Copy(folder: folder, date: date, files: items)
        } catch {
            try? disk.removeItem(at: unfinished) // written just now, by nobody else
            throw error
        }
    }

    /// To the disk itself, so that a list never stands there without its files after a drive was pulled.
    private func flush(_ file: URL) throws {
        let handle = try FileHandle(forReadingFrom: file)
        defer { try? handle.close() }
        try handle.synchronize()
    }

    /// Takes away the oldest over the limit: only whole copies, only when nothing else lies in them, and file by file from their lists.
    private func tidy(_ made: Copy) {
        let whole = all().whole
        guard whole.contains(where: { $0.folder.lastPathComponent == made.folder.lastPathComponent }) else { return }
        for old in whole.dropFirst(Self.most) {
            let known = Set(old.files.map { "files/\($0.path)" } + [Self.list]), top = old.folder.path
            let paths = (disk.enumerator(atPath: top)?.compactMap { $0 as? String }) ?? []
            func isFolder(_ path: String) -> Bool { (try? disk.attributesOfItem(atPath: "\(top)/\(path)"))?[.type] as? FileAttributeType == .typeDirectory }
            let folders = paths.filter(isFolder)
            guard Set(paths).subtracting(folders).subtracting(known).allSatisfy({ $0.hasSuffix(".DS_Store") }) else { continue }
            unlink("\(top)/\(Self.list)") // first: from here on it is no copy
            for item in old.files { unlink("\(top)/files/\(item.path)") }
            for folder in folders.sorted(by: { $0.count > $1.count }) { rmdir("\(top)/\(folder)") } // these refuse a folder that is not empty
            rmdir(top)
        }
    }

    // -- Going back to one

    /// Every file is fetched and checked in a folder of our own before the present saves are touched. Those are backed up first.
    func restore(_ copy: Copy) throws {
        let own = saves.kept.appendingPathComponent(".fetched-\(UUID().uuidString)")
        defer { try? disk.removeItem(at: own) }
        for item in copy.files {
            guard Self.inside(item.path) else { throw Trouble.damaged(item.path) }
            let from = file(item, copy), to = own.appendingPathComponent("files/\(item.path)")
            guard let there = size(from) else { throw Trouble.lacking(item.path) }
            guard there == item.size else { throw Trouble.damaged(item.path) }
            do { try disk.createDirectory(at: to.deletingLastPathComponent(), withIntermediateDirectories: true) } catch { throw words(error, own: true) }
            do { try disk.copyItem(at: from, to: to) } catch {
                let why = words(error, own: true)
                if case .full = why { throw why }
                throw Trouble.lacking(item.path) // a file that is only a name, and could not be fetched
            }
            guard size(to) == item.size, (try? Maker.digest(of: to)) == item.sha256 else { throw Trouble.damaged(item.path) }
        }
        do { try saves.restore(Saves.Backup(folder: own, date: copy.date, note: "", files: copy.files.count, size: copy.size)) }
        catch let error as Saves.Trouble { throw error } catch { throw words(error, own: true) }
    }

    // -- What went wrong

    private func there() throws {
        var folder: ObjCBool = false
        guard disk.fileExists(atPath: picked.path, isDirectory: &folder), folder.boolValue else { throw Trouble.gone(picked.lastPathComponent) } // never made anew: the disk may only be away
    }
    private func words(_ error: Error, own: Bool = false) -> Trouble {
        if let known = error as? Trouble { return known }
        let name = own ? "Homeport's own folder on this Mac" : picked.lastPathComponent
        var next: NSError? = error as NSError
        while let one = next {
            if one.domain == NSCocoaErrorDomain {
                if one.code == NSFileWriteOutOfSpaceError { return .full(name) }
                if [NSFileWriteNoPermissionError, NSFileWriteVolumeReadOnlyError].contains(one.code) { return .readOnly(name) }
            } else if one.domain == NSPOSIXErrorDomain {
                if [ENOSPC, EDQUOT].contains(Int32(one.code)) { return .full(name) }
                if [EACCES, EPERM, EROFS].contains(Int32(one.code)) { return .readOnly(name) }
            }
            next = one.userInfo[NSUnderlyingErrorKey] as? NSError
        }
        if !own, (try? there()) == nil { return .gone(name) }
        return .other(error.localizedDescription)
    }
}

/// The folder for copies, and copying after each play. For all games together.
@MainActor final class Keeper: ObservableObject {
    @Published private(set) var folder: URL?
    @Published var after: Bool { didSet { store.set(after, forKey: "copiesAfterPlay"); if after { catchUp() } } }
    @Published private(set) var troubles: [String: String] = [:] // by game: why its last copy was not made
    @Published private(set) var made = 0                         // grows with each copy, so that a page looks again
    private let library: Library, store: UserDefaults
    private var last: Task<Void, Never>?                         // one after the other

    init(_ library: Library, _ store: UserDefaults = .standard) {
        self.library = library
        self.store = store
        folder = store.string(forKey: "copiesFolder").map { URL(fileURLWithPath: $0) }
        after = store.bool(forKey: "copiesAfterPlay")
    }

    func use(_ new: URL?) {
        store.set(new?.path, forKey: "copiesFolder")
        folder = new
        troubles = [:]
        if new == nil { after = false } else if after { catchUp() }
    }
    func choose() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.message = "Choose a folder for copies of your saves: on another disk, or in iCloud Drive."
        panel.prompt = "Use This Folder"
        if panel.runModal() == .OK, let new = panel.url { use(new) }
    }

    func copies(_ game: String) -> Copies? {
        folder.map { Copies(game: game, saves: Saves(game, app: library.apps[game], support: library.support), picked: $0) }
    }

    /// Games that were played and are closed again.
    func played(_ games: Set<String>) { if after { copy(games.sorted()) } }
    /// What was played while Homeport was closed. A game with nothing new costs only a look.
    func catchUp() { if after { copy(library.apps.keys.sorted()) } }

    @discardableResult func copy(_ games: [String]) -> Task<Void, Never> {
        let before = last
        let task = Task {
            await before?.value
            for game in games {
                guard let copies = copies(game), NSRunningApplication.runningApplications(withBundleIdentifier: "local.homeport.\(game)").isEmpty else { continue }
                let result = await Task.detached(priority: .utility) { Result { try copies.make() } }.value
                switch result {
                case .success(let new):
                    troubles[game] = nil
                    if new != nil { made += 1 }
                case .failure(let error): troubles[game] = error.localizedDescription
                }
            }
        }
        last = task
        return task
    }
}
