import AppKit
import CoreFoundation
import CoreImage

/// A game that Homeport knows: from games/, or one that the player added, which app/own_games.py wrote down.
struct Game: Decodable, Identifiable, Hashable {
    struct Program: Decodable, Hashable { let version: String; var sha256: String? }
    struct Download: Decodable, Hashable { let url: URL, size: String, site: String, sha256: String? }
    let id: String, title: String, maker: String, year: Int?, about: String, known: String, tint: String?
    let program: Program, download: Download?, keys: [[String]]
    var own: Bool?
    var isOwn: Bool { own == true }
    /// Who made it and when, as far as that is known.
    var origin: String { year.map { "\(maker), \($0)" } ?? maker }
}

/// The recipe schema, checked the same way as app/make_game.py so a broken recipe is shown, never hidden.
struct RecipeCheck {
    static let topKeys: Set<String> = ["id", "title", "maker", "year", "about", "known", "tint", "program", "programs", "files", "may_lack",
                                       "start_in", "higher_level_device", "starts", "args", "modules", "download", "keys", "picture", "exit_codes", "own"]
    static let programKeys: Set<String> = ["path", "sha256", "version"]
    static let downloadKeys: Set<String> = ["url", "size", "site", "sha256"]
    static let pictureKeys: Set<String> = ["at", "options", "timeout", "required", "mode"]

    static func number(_ value: Any?) -> NSNumber? {
        guard let number = value as? NSNumber, CFGetTypeID(number) != CFBooleanGetTypeID() else { return nil }
        return number
    }
    static func int(_ value: Any?) -> Int? {
        guard let number = number(value), !CFNumberIsFloatType(number) else { return nil }
        return number.intValue
    }
    static func bool(_ value: Any?) -> Bool? {
        guard let number = value as? NSNumber, CFGetTypeID(number) == CFBooleanGetTypeID() else { return nil }
        return number.boolValue
    }
    static func string(_ value: Any?) -> String? { value as? String }
    static func null(_ value: Any?) -> Bool { value == nil || value is NSNull }
    static func extra(_ dictionary: [String: Any], _ allowed: Set<String>) -> String {
        dictionary.keys.filter { !allowed.contains($0) }.sorted().joined(separator: ", ")
    }
    static func relativePattern(_ value: Any?, glob: Bool = true) -> Bool {
        guard let text = value as? String, !text.isEmpty, !text.contains("\0"), !text.contains("\\"), !text.hasPrefix("/") else { return false }
        let parts = text.components(separatedBy: "/")
        guard parts.allSatisfy({ !$0.isEmpty && $0 != "." && $0 != ".." }) else { return false }
        return glob || !text.contains(where: { "*?[".contains($0) })
    }
    static func hex(_ value: Any?, count: Int) -> Bool {
        guard let text = value as? String, text.count == count else { return false }
        return text.allSatisfy { "0123456789abcdefABCDEF".contains($0) }
    }
    static func lowerHex(_ value: Any?, count: Int) -> Bool {
        guard let text = value as? String, hex(text, count: count) else { return false }
        return !text.contains(where: { $0.isUppercase })
    }
    static func address(_ value: Any?) -> Bool {
        guard let text = value as? String, text.hasPrefix("0x"), text.count > 2 else { return false }
        return text.dropFirst(2).allSatisfy { $0.isHexDigit }
    }
    static func strings(_ value: Any?) -> [String]? {
        guard let array = value as? [Any] else { return nil }
        let result = array.compactMap { $0 as? String }
        return result.count == array.count ? result : nil
    }
    static func url(_ value: Any?) -> Bool {
        guard let text = value as? String, let parsed = URL(string: text), let scheme = parsed.scheme?.lowercased(),
              scheme == "http" || scheme == "https", let host = parsed.host, !host.isEmpty else { return false }
        return true
    }

    /// As app/more_programs.py checks them.
    static func otherPrograms(_ value: Any?, first: String) -> [String] {
        if null(value) { return [] }
        guard let list = value as? [[String: Any]], list.count <= 8 else { return ["programs must be a list of at most 8 objects"] }
        var errors: [String] = [], seen: Set<String> = [first.lowercased()]
        for program in list {
            let unknown = extra(program, ["path", "sha256", "role", "title", "modules"]), role = string(program["role"]) ?? ""
            if !unknown.isEmpty { errors.append("unknown field in programs: \(unknown)") }
            if let path = string(program["path"]), relativePattern(path, glob: false), !path.contains("\t"), !path.contains("\n") {
                if !seen.insert(path.lowercased()).inserted { errors.append("programs: \(path) is there twice") }
            } else { errors.append("programs: path must be a relative path inside the game") }
            if !lowerHex(program["sha256"], count: 64) { errors.append("programs: sha256 must be 64 lowercase hex digits") }
            if !["part", "setup", "helper"].contains(role) { errors.append("programs: role must be one of part, setup, helper") }
            let title = program["title"] == nil ? (role == "setup" ? "" : "none") : string(program["title"]) ?? ""
            if title.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty { errors.append("programs: a setup must have a title") }
            if let modules = program["modules"], strings(modules)?.allSatisfy({ relativePattern($0, glob: false) }) != true {
                errors.append("programs: modules must be a list of relative DLL paths")
            }
        }
        return errors
    }

    static func validate(_ data: Data) -> [String] {
        guard let root = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any] else { return ["not a JSON object"] }
        var errors: [String] = []
        let unknown = extra(root, topKeys)
        if !unknown.isEmpty { errors.append("unknown field(s): \(unknown)") }
        for key in ["id", "title", "maker", "about"] {
            guard let text = string(root[key]), !text.trimmingCharacters(in: .whitespaces).isEmpty else {
                errors.append("\(key) must be a non-empty string"); continue
            }
        }
        if let id = string(root["id"]), id.range(of: "^[a-z0-9][a-z0-9_-]*$", options: .regularExpression) == nil {
            errors.append("id must use lowercase letters, digits, - and _")
        }
        if string(root["known"]) == nil { errors.append("known must be a string") }
        if let year = root["year"], !null(year), !(1970...2100).contains(int(year) ?? 0) { errors.append("year must be a year between 1970 and 2100") }
        if let own = root["own"], bool(own) == nil { errors.append("own must be true or false") }
        if let tint = root["tint"], !null(tint), !hex(tint, count: 6) {
            errors.append("tint must be 6 hex digits")
        }
        if let program = root["program"] as? [String: Any] {
            let unknown = extra(program, programKeys)
            if !unknown.isEmpty { errors.append("unknown program field(s): \(unknown)") }
            if !relativePattern(program["path"], glob: false) { errors.append("program.path must be a relative path inside the game") }
            if let version = string(program["version"]), !version.trimmingCharacters(in: .whitespaces).isEmpty {} else { errors.append("program.version must be a non-empty string") }
            if !lowerHex(program["sha256"], count: 64) {
                errors.append("program.sha256 must be 64 lowercase hex digits")
            }
        } else { errors.append("program must be an object") }
        errors += otherPrograms(root["programs"], first: string((root["program"] as? [String: Any])?["path"]) ?? "")
        if let files = root["files"] {
            if let list = strings(files), list.allSatisfy({ relativePattern($0) }) {} else { errors.append("files must be a list of relative file or folder patterns") }
        }
        if let mayLack = root["may_lack"] {
            if let list = strings(mayLack), list.allSatisfy({ relativePattern($0) }) {} else { errors.append("may_lack must be a list of relative file patterns") }
        }
        if let startIn = root["start_in"], !null(startIn), !relativePattern(startIn, glob: false) {
            errors.append("start_in must be a relative folder inside the game")
        }
        if let higher = root["higher_level_device"], bool(higher) == nil { errors.append("higher_level_device must be true or false") }
        if let starts = root["starts"] {
            if let list = strings(starts), list.allSatisfy({ address($0) }) {} else { errors.append("starts must be a list of hex addresses like 0x401000") }
        }
        if let args = root["args"] {
            if let list = strings(args), list.allSatisfy({ !$0.isEmpty && !$0.contains("\0") }) {} else { errors.append("args must be a list of non-empty strings") }
        }
        if let modules = root["modules"] {
            if let list = strings(modules), list.allSatisfy({ relativePattern($0) }) {} else { errors.append("modules must be a list of relative DLL path patterns") }
        }
        if let keys = root["keys"] as? [Any] {
            let pairs = keys.compactMap { $0 as? [Any] }
            if pairs.count != keys.count || pairs.contains(where: { pair in pair.count != 2 || !(pair[0] is String) || !(pair[1] is String) }) {
                errors.append("keys must be a list of [keys, action] pairs of strings")
            }
        } else { errors.append("keys must be a list of [keys, action] pairs of strings") }
        if let download = root["download"], !null(download) {
            if let dictionary = download as? [String: Any] {
                let unknown = extra(dictionary, downloadKeys)
                if !unknown.isEmpty { errors.append("unknown download field(s): \(unknown)") }
                if !url(dictionary["url"]) { errors.append("download.url must be an http or https URL") }
                if let site = string(dictionary["site"]), !site.trimmingCharacters(in: .whitespaces).isEmpty {} else { errors.append("download.site must be a non-empty string") }
                if string(dictionary["size"]) == nil { errors.append("download.size must be a string (it may be empty)") }
                if let hash = dictionary["sha256"], !null(hash) {
                    if !lowerHex(hash, count: 64) { errors.append("download.sha256 must be 64 lowercase hex digits") }
                }
            } else { errors.append("download must be an object or null") }
        }
        let picture = root["picture"]
        if let picture = picture, !null(picture) {
            if let dictionary = picture as? [String: Any] {
                let unknown = extra(dictionary, pictureKeys)
                if !unknown.isEmpty { errors.append("unknown picture field(s): \(unknown)") }
                if let at = int(dictionary["at"]) { if at < 0 { errors.append("picture.at must be a non-negative whole number of milliseconds") } }
                else { errors.append("picture.at must be a non-negative whole number of milliseconds") }
                if let options = dictionary["options"], !null(options) {
                    if let words = strings(options) {
                        for (n, word) in words.enumerated() where word == "--answer" && !(n + 1 < words.count && words[n + 1].contains("=")) {
                            errors.append("picture.options: --answer needs the title of the box, <ms>:<title>=<button>")
                        }
                    } else { errors.append("picture.options must be a list of strings") }
                }
                if let timeout = dictionary["timeout"], !null(timeout) {
                    if let value = number(timeout)?.doubleValue { if value <= 0 { errors.append("picture.timeout must be a positive number of seconds") } }
                    else { errors.append("picture.timeout must be a positive number of seconds") }
                }
                if let required = dictionary["required"], bool(required) == nil { errors.append("picture.required must be true or false") }
                if let mode = dictionary["mode"], !null(mode) {
                    if !["required", "warn"].contains(mode as? String ?? "") { errors.append("picture.mode must be \"required\" or \"warn\"") }
                }
                if let codes = root["exit_codes"] as? [Any] {
                    if !codes.allSatisfy({ int($0) != nil }) { errors.append("exit_codes must be a list of integers when a preview is set") }
                } else { errors.append("exit_codes must be a list of integers when a preview is set") }
            } else { errors.append("picture must be an object or null") }
        } else if let codes = root["exit_codes"], !null(codes) {
            if let list = codes as? [Any] {
                if !list.allSatisfy({ int($0) != nil }) { errors.append("exit_codes must be a list of integers") }
            } else { errors.append("exit_codes must be a list of integers") }
        }
        return errors
    }
}

/// The games: those with a recipe, those that the player added, and the apps made from them.
@MainActor final class Library: ObservableObject {
    @Published private(set) var apps: [String: URL] = [:]
    @Published private(set) var modern: Set<String> = []    // made with a runner that reads the player's settings
    @Published private(set) var counting: Set<String> = []  // these also count their playtime, show their pictures a second and say how they ended
    @Published private(set) var limiting: Set<String> = []  // and these hold a limit of pictures a second
    @Published private(set) var shutting: Set<String> = []  // and these can be kept off the network
    @Published private(set) var sharpening: Set<String> = [] // and these know every pixel of a sharp display, unless told not to
    @Published private(set) var measuring: Set<String> = []  // and these have a panel with more numbers than the pictures a second
    @Published private(set) var marks: [String: String] = [:] // which parts of Homeport each was made with: see Renewal.swift
    @Published private(set) var setUps: [String: [SetUp]] = [:] // the setup programs that each has beside itself
    @Published private(set) var folder: URL                 // where the apps are
    @Published private(set) var problems: [String] = []     // broken recipes: shown, never silently dropped
    let support: URL                                        // where games save, each in a folder of its own
    @Published private(set) var games: [Game]               // by their titles
    private let listed: [Game]                              // these have a recipe in games/
    let parts: URL
    private let pictures = GamePictures()
    let store: UserDefaults                                 // the player's preferences; the tests hand in their own
    let ours: String?                                       // the same for the games made now

    init(_ store: UserDefaults = .standard) {
        self.store = store
        parts = Bundle.main.resourceURL!.appendingPathComponent("parts")
        ours = try? String(contentsOf: parts.appendingPathComponent("version"), encoding: .utf8).trimmingCharacters(in: .whitespacesAndNewlines)
        folder = store.string(forKey: "folder").map { URL(fileURLWithPath: $0) }
            ?? FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Applications")
        support = store.string(forKey: "support").map { URL(fileURLWithPath: $0) }
            ?? FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support")
        let files = (try? FileManager.default.contentsOfDirectory(at: parts.appendingPathComponent("games"), includingPropertiesForKeys: nil)) ?? []
        var loaded: [Game] = [], found: [String] = [], seen: [String: String] = [:]
        for file in files.filter({ $0.pathExtension == "json" }).sorted(by: { $0.lastPathComponent < $1.lastPathComponent }) {
            do {
                let data = try Data(contentsOf: file)
                let errors = RecipeCheck.validate(data)
                if !errors.isEmpty {
                    found.append("\(file.lastPathComponent): \(errors.joined(separator: "; "))")
                    continue
                }
                let game = try JSONDecoder().decode(Game.self, from: data)
                if let first = seen[game.id] {
                    found.append("\(file.lastPathComponent): id \"\(game.id)\" is also used by \(first)")
                    continue
                }
                seen[game.id] = file.lastPathComponent
                loaded.append(game)
            } catch {
                found.append("\(file.lastPathComponent): \(error.localizedDescription)")
            }
        }
        listed = loaded
        games = []
        problems = found
        refresh()
    }

    /// Where app/own_games.py writes down the games that have no recipe.
    private var added: URL { support.appendingPathComponent("Homeport/Games") }
    private static func own(_ file: URL) -> Game? {
        guard let data = try? Data(contentsOf: file), RecipeCheck.validate(data).isEmpty, let game = try? JSONDecoder().decode(Game.self, from: data), game.isOwn else { return nil }
        return game
    }
    /// What an app says of itself goes first: it may be another version of a game with a recipe, or one that came back from the Trash.
    private func known(_ apps: [String: URL]) -> [Game] {
        var all = Dictionary(uniqueKeysWithValues: listed.map { ($0.id, $0) })
        for file in (try? FileManager.default.contentsOfDirectory(at: added, includingPropertiesForKeys: nil)) ?? [] where file.pathExtension == "json" {
            if let game = Self.own(file), all[game.id] == nil { all[game.id] = game }
        }
        for (id, app) in apps {
            if let game = Self.own(app.appendingPathComponent("Contents/Resources/homeport-game.json")), game.id == id { all[id] = game }
        }
        return all.values.sorted {
            let order = $0.title.localizedStandardCompare($1.title)
            return order == .orderedSame ? $0.id < $1.id : order == .orderedAscending
        }
    }
    /// A game that the player added and does not want to see any more. Its saves stay, and its app has all that it takes to come back.
    func forget(_ game: Game) {
        guard game.isOwn else { return }
        try? FileManager.default.removeItem(at: added.appendingPathComponent(game.id + ".json"))
        refresh()
    }

    func refresh() {
        let found = (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
        var now: [String: URL] = [:], new: Set<String> = [], newer: Set<String> = [], newest: Set<String> = [], last: Set<String> = [], sharp: Set<String> = [], panels: Set<String> = [], made: [String: String] = [:], beside: [String: [SetUp]] = [:]
        for app in found where app.pathExtension == "app" {
            let info = NSDictionary(contentsOf: app.appendingPathComponent("Contents/Info.plist"))
            guard let id = info?["MadeFromGame"] as? String else { continue }
            now[id] = app
            made[id] = info?["HomeportParts"] as? String
            let programs = SetUp.of(app, info)
            if !programs.isEmpty { beside[id] = programs }
            if let version = info?["HomeportSettings"] as? Int { new.insert(id); if version > 1 { newer.insert(id) }; if version > 2 { newest.insert(id) }; if version > 3 { last.insert(id) }; if version > 4 { sharp.insert(id) }; if version > 5 { panels.insert(id) } }
        }
        let all = known(now)
        if all != games { games = all }
        if pictures.look(now), now == apps { objectWillChange.send() } // the same games, one with another picture
        if beside != setUps { setUps = beside }
        if now != apps { apps = now }
        if new != modern { modern = new }
        if newer != counting { counting = newer }
        if newest != limiting { limiting = newest }
        if last != shutting { shutting = last }
        if sharp != sharpening { sharpening = sharp }
        if panels != measuring { measuring = panels }
        if made != marks { marks = made }
    }

    /// Homeport's own folder: what it did, and the saves it keeps.
    var own: URL { support.appendingPathComponent("Homeport") }
    /// Games that were unpacked, so that the next making need not do it again: app/room.py keeps them few.
    var unpacked: URL { own.appendingPathComponent("Unpacked") }
    var keepsUnpacked: Bool {
        get { store.object(forKey: "keepsUnpacked") as? Bool ?? true }
        set { objectWillChange.send(); store.set(newValue, forKey: "keepsUnpacked") }
    }
    /// What making a game may take of this Mac.
    var workload: Workload {
        get { Workload(store) }
        set { objectWillChange.send(); newValue.keep(in: store) }
    }

    /// Another folder for the apps. The ones already made move with it; returns those that could not.
    func use(_ new: URL) -> [String] {
        guard new.standardizedFileURL != folder.standardizedFileURL else { return [] }
        var left: [String] = []
        for (id, app) in apps {
            do { try FileManager.default.moveItem(at: app, to: new.appendingPathComponent(app.lastPathComponent)) } catch { left.append(games.first { $0.id == id }?.title ?? id) }
        }
        store.set(new.path, forKey: "folder")
        folder = new
        refresh()
        return left.sorted()
    }

    /// The picture taken when the app was made: whole, small for a list, and blurred to put behind the window.
    func picture(_ game: Game) -> NSImage? { pictures.picture(game.id) }
    func small(_ game: Game) -> NSImage? { pictures.list(game.id) }
    func blur(_ game: Game) -> NSImage? { pictures.behind(game.id) }
    func prepare(_ game: Game) { pictures.prepare(game.id) }

    func icon(_ game: Game) -> NSImage? { apps[game.id].map { NSWorkspace.shared.icon(forFile: $0.path) } }

    /// Moves the app to the Trash and says where it is there.
    func remove(_ game: Game) async throws -> URL? {
        guard let app = apps[game.id] else { return nil }
        let places = try await NSWorkspace.shared.recycle([app])
        if game.isOwn { forget(game) } else { refresh() }
        return places[app] ?? places.values.first
    }
}
