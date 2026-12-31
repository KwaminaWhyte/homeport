import AppKit

/// A game that an earlier Homeport made. Its app has its own runner and code, so a newer Homeport changes nothing in it until it is
/// converted again. That is the usual way of making it; Works backs up the saves first, and app/replacing.py puts the new app in the
/// place of the old one only when it is whole and has shown its picture.
enum Age: Equatable {
    case current, older, unmarked, newer // unmarked: from before apps said what they are made with

    /// Both are "<day> <number of the parts>", as app/parts.sh writes them. Without one of our own there is nothing to compare.
    init(_ mark: String?, ours: String?) {
        guard let ours = ours.map({ $0.split(separator: " ") }), ours.count == 2 else { self = .current; return }
        guard let mark = mark?.split(separator: " "), mark.count == 2 else { self = .unmarked; return }
        self = mark[1] == ours[1] ? .current : mark[0] > ours[0] ? .newer : .older
    }
    var again: Bool { self == .older || self == .unmarked }
}

extension Library {
    func age(_ game: Game) -> Age { apps[game.id] == nil ? .current : Age(marks[game.id], ours: ours) }

    /// Whether it is open, however it was started.
    static func isOpen(_ id: String) -> Bool { NSRunningApplication.runningApplications(withBundleIdentifier: "local.homeport.\(id)").contains { !$0.isTerminated } }
}

/// Parts that the game asked for while it was played and that no app made so far had: app/found_modules.py takes them along.
enum Missing {
    static func names(_ id: String, _ support: URL) -> [String] {
        let folder = support.appendingPathComponent("\(id)/not converted")
        func lines(_ name: String) -> [String] { ((try? Data(contentsOf: folder.appendingPathComponent(name))).map { String(decoding: $0, as: UTF8.self) } ?? "").split(separator: "\n").map(String.init) }
        let tried = Set(lines("tried.txt")), game = support.appendingPathComponent("\(id)/game").resolvingSymlinksInPath().path + "/"
        let modules = lines("list.txt").filter { !tried.contains($0) }.compactMap { $0.split(separator: " ", maxSplits: 1).last }
        let programs = lines("programs.txt").filter { !tried.contains($0) }.compactMap { line -> Substring? in
            let part = line.split(separator: "\t", maxSplits: 1)
            return part.count == 2 && ["part", "helper"].contains(part[0]) && URL(fileURLWithPath: String(part[1])).resolvingSymlinksInPath().path.hasPrefix(game) ? part[1] : nil
        }
        var names: [String] = []
        for name in (modules + programs).map({ ($0 as NSString).lastPathComponent }) where !names.contains(name) { names.append(name) }
        return names
    }
}

extension Works {
    enum Source: Equatable { case copy(URL), download, gone(URL?) } // gone: the player has to say where a copy is
    /// Where a game comes from when it is made once more: what it was made from last time, or the download that it was.
    func source(_ game: Game) -> Source {
        guard let last = diary.places[game.id] ?? diary.jobs.first(where: { $0.game == game.id && $0.state == .done })?.copy else { return game.download == nil ? .gone(nil) : .download }
        return FileManager.default.fileExists(atPath: last.path) ? .copy(last) : .gone(last)
    }

    /// Before a game that is there is made once more: why that cannot be, or nil when its saves are safe.
    func ready(_ game: Game, _ copy: URL?) async -> Maker.Trouble? {
        guard let app = library.apps[game.id] else { return nil }
        if isOpen(game.id) { return .init(game: game.id, text: "\(game.title) is open.", detail: "Quit it first, then convert it again.") }
        if let copy, copy.hasDirectoryPath || copy.pathExtension.lowercased() == "exe" || (try? copy.resourceValues(forKeys: [.isDirectoryKey]))?.isDirectory == true, // looking into a package twice would take too long
           let report = await maker.check(copy), ["work", "never"].contains(report.verdict) {
            return .init(game: game.id, text: report.title.hasSuffix(".") ? report.title : report.title + ".", detail: report.advice.joined(separator: " "))
        }
        let saves = Saves(game.id, app: app, support: library.support)
        do { _ = try await Task.detached { try saves.backUp("Before converting again") }.value } catch {
            return .init(game: game.id, text: "Its saves could not be backed up, so nothing was started.", detail: error.localizedDescription)
        }
        return nil
    }
    static let kept = "The game you have is as it was, and so are its saves."
}
