import AppKit
import CoreImage

/// One entry of the list in games/.
struct Game: Decodable, Identifiable, Hashable {
    struct Program: Decodable, Hashable { let version: String }
    struct Download: Decodable, Hashable { let url: URL, size: String, site: String }
    let id: String, title: String, maker: String, year: Int, about: String, known: String, tint: String?
    let program: Program, download: Download?, keys: [[String]]
}

/// The games on the list and the apps already made from them.
@MainActor final class Library: ObservableObject {
    @Published private(set) var apps: [String: URL] = [:]
    @Published private(set) var modern: Set<String> = []    // made with a runner that reads the player's settings
    @Published private(set) var folder: URL                 // where the apps are
    let support: URL                                        // where games save, each in a folder of its own
    let games: [Game]
    let parts: URL

    init() {
        parts = Bundle.main.resourceURL!.appendingPathComponent("parts")
        folder = UserDefaults.standard.string(forKey: "folder").map { URL(fileURLWithPath: $0) }
            ?? FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Applications")
        support = UserDefaults.standard.string(forKey: "support").map { URL(fileURLWithPath: $0) }
            ?? FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support")
        let files = (try? FileManager.default.contentsOfDirectory(at: parts.appendingPathComponent("games"), includingPropertiesForKeys: nil)) ?? []
        games = files.filter { $0.pathExtension == "json" }
            .compactMap { try? JSONDecoder().decode(Game.self, from: Data(contentsOf: $0)) }
            .sorted { $0.title.localizedStandardCompare($1.title) == .orderedAscending }
        refresh()
    }

    func refresh() {
        let found = (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
        var now: [String: URL] = [:], new: Set<String> = []
        for app in found where app.pathExtension == "app" {
            let info = NSDictionary(contentsOf: app.appendingPathComponent("Contents/Info.plist"))
            guard let id = info?["MadeFromGame"] as? String else { continue }
            now[id] = app
            if info?["HomeportSettings"] != nil { new.insert(id) }
        }
        if now != apps { apps = now }
        if new != modern { modern = new }
    }

    /// Homeport's own folder: what it did, and the saves it keeps.
    var own: URL { support.appendingPathComponent("Homeport") }

    /// Another folder for the apps. The ones already made move with it; returns those that could not.
    func use(_ new: URL) -> [String] {
        guard new.standardizedFileURL != folder.standardizedFileURL else { return [] }
        var left: [String] = []
        for (id, app) in apps {
            do { try FileManager.default.moveItem(at: app, to: new.appendingPathComponent(app.lastPathComponent)) } catch { left.append(games.first { $0.id == id }?.title ?? id) }
        }
        UserDefaults.standard.set(new.path, forKey: "folder")
        folder = new
        refresh()
        return left.sorted()
    }

    /// The picture taken when the app was made, and a small blurred copy of it to put behind the window.
    func picture(_ game: Game) -> NSImage? { pictures(game)?.sharp }
    func blur(_ game: Game) -> NSImage? { pictures(game)?.small }

    private struct Pictures { let date: Date, sharp: NSImage, small: NSImage }
    private var kept: [String: Pictures] = [:]

    private func pictures(_ game: Game) -> Pictures? {
        guard let file = apps[game.id]?.appendingPathComponent("Contents/Resources/picture.png"),
              let date = (try? FileManager.default.attributesOfItem(atPath: file.path))?[.modificationDate] as? Date else { return nil }
        if let known = kept[game.id], known.date == date { return known }
        guard let sharp = NSImage(contentsOf: file) else { return nil }
        guard let whole = CIImage(contentsOf: file) else { return nil }
        let little = whole.transformed(by: CGAffineTransform(scaleX: 96 / whole.extent.width, y: 72 / whole.extent.height))
        let place = CGRect(x: 0, y: 0, width: 96, height: 72)
        guard let soft = CIContext().createCGImage(little.clampedToExtent().applyingGaussianBlur(sigma: 9), from: place) else { return nil }
        let small = NSImage(cgImage: soft, size: place.size)
        let made = Pictures(date: date, sharp: sharp, small: small)
        kept[game.id] = made
        return made
    }

    func icon(_ game: Game) -> NSImage? { apps[game.id].map { NSWorkspace.shared.icon(forFile: $0.path) } }

    /// Moves the app to the Trash and says where it is there.
    func remove(_ game: Game) async throws -> URL? {
        guard let app = apps[game.id] else { return nil }
        let places = try await NSWorkspace.shared.recycle([app])
        refresh()
        return places[app] ?? places.values.first
    }
}
