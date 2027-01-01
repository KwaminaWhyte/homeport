import Foundation
import GameController

/// What Homeport needs of a Mac, and whether it is there. It only looks: nothing is changed, installed or sent.
///
/// Homeport brings its own compiler, Python and unpackers (app/parts.sh), so it needs neither Xcode nor Apple's command line
/// tools. Of macOS itself it uses three programs, which are part of the system: see TOOL_FALLBACKS in app/make_game.py.
struct MacCheck: Codable, Equatable, Sendable {
    enum State: String, Codable, Sendable { case there, missing, note } // a note is worth knowing, and stops nothing
    enum Fix: String, Codable, CaseIterable, Sendable {
        case update, storage, homeport, bluetooth, activity

        var words: String {
            switch self {
            case .update: "Open Software Update"
            case .storage: "Open Storage settings"
            case .homeport: "Get Homeport again"
            case .bluetooth: "Open Bluetooth settings"
            case .activity: "Open Activity Monitor"
            }
        }
        var place: URL {
            switch self {
            case .update: URL(string: "x-apple.systempreferences:com.apple.Software-Update-Settings.extension")!
            case .storage: URL(string: "x-apple.systempreferences:com.apple.settings.Storage")!
            case .homeport: URL(string: "https://github.com/KwaminaWhyte/homeport/releases")!
            case .bluetooth: URL(string: "x-apple.systempreferences:com.apple.BluetoothSettings")!
            case .activity: URL(fileURLWithPath: "/System/Applications/Utilities/Activity Monitor.app")
            }
        }
    }
    struct Item: Codable, Equatable, Identifiable, Sendable { let id: String, name: String, state: State, words: String, fix: Fix? }

    let items: [Item]
    var missing: [Item] { items.filter { $0.state == .missing } }
    var title: String { missing.isEmpty ? "This Mac is ready" : missing.count == 1 ? "One thing is missing" : "\(missing.count) things are missing" }

    /// For the clipboard and for --check-mac.
    var text: String {
        ([title] + items.map { item in
            let mark = switch item.state { case .there: "ok     "; case .missing: "MISSING"; case .note: "note   " }
            return "\(mark)  \(item.name): \(item.words)" + (item.state == .missing ? item.fix.map { " (\($0.words))" } ?? "" : "")
        }).joined(separator: "\n")
    }

    // -- What was seen, apart from what it means, so that tests can say what they like

    struct Facts: Sendable {
        var system = ProcessInfo.processInfo.operatingSystemVersion, least = [27, 0]
        var silicon = true, chip = "", memory: UInt64 = 0
        var free: Int64?                    // bytes, on the fuller of the disks that are used
        var tools: [String] = []            // of macOS, not found
        var parts: [String] = []            // of Homeport, not found
        var broken: [String] = []           // there, but do not start
        var controllers: [String] = []
    }

    static let small: Int64 = 2_000_000_000, roomy: Int64 = 20_000_000_000 // peel.py alone keeps 1 GB free
    static let systemTools = ["codesign": "/usr/bin/codesign", "sips": "/usr/bin/sips", "cp": "/bin/cp"]
    /// What app/parts.sh and app/tools.sh put in.
    static let programs = ["python/bin/python3", "compiler/bin/clang", "compiler/bin/ld64.lld", "runner", "runner64", "icon",
                           "tools/7zz", "tools/unar", "tools/lsar", "tools/unshield", "tools/innoextract", "tools/sfextract", "tools/unarc"]
    static let files = ["make_game.py", "build_code.py", "check_game.py", "confined.py", "peel.py", "peel_formats.py", "runtimes.py", "convert_alone.py", "convert/convert.py", "convert/microsoft.py", "convert/guest.h", "convert/convert64.py", "convert/guest64.h", "packages/capstone",
                        "packages/pefile.py", "games", "rr95data", "licences", "libraries/libSDL3.0.dylib", "libraries/libfluidsynth.3.dylib", "libraries/libMoltenVK.dylib", "libraries/libdxvk_d3d9.dylib", "libraries/libdxvk_d3d11.dylib", "libraries/libdxvk_dxgi.dylib",
                        "unity.py", "unity_build.py", "mono/2020.3/libmonoboehm-2.0.1.dylib", "mono/2021.3/libmonoboehm-2.0.1.dylib", "mono/2022.3/libmonoboehm-2.0.1.dylib", "mono/6000.0/libmonoboehm-2.0.1.dylib", "replacing.py", "version"]

    init(items: [Item]) { self.items = items }
    init(_ facts: Facts) {
        func gigabytes(_ bytes: Int64) -> String { bytes < 10_000_000_000 ? ByteCountFormatter.string(fromByteCount: bytes, countStyle: .file) : "\(bytes / 1_000_000_000) GB" }
        let have = [facts.system.majorVersion, facts.system.minorVersion], version = "macOS \(have[0]).\(have[1])", least = facts.least.map(String.init).joined(separator: ".")
        let new = !have.lexicographicallyPrecedes(facts.least)
        var items = [
            Item(id: "macos", name: "macOS", state: new ? .there : .missing, words: new ? "\(version). Homeport needs \(least) or later." : "This is \(version). Homeport needs \(least) or later.", fix: new ? nil : .update),
            Item(id: "chip", name: "Apple silicon", state: facts.silicon ? .there : .missing,
                 words: facts.silicon ? "\(facts.chip.isEmpty ? "Apple" : facts.chip)." : "This Mac has an Intel processor. Homeport's games only run on Macs with an Apple chip, M1 or later.", fix: nil)]
        items.append(facts.tools.isEmpty
            ? Item(id: "tools", name: "Apple's own tools", state: .there, words: "They came with macOS. You do not need Xcode or its command line tools.", fix: nil)
            : Item(id: "tools", name: "Apple's own tools", state: .missing, words: "Not found: \(facts.tools.joined(separator: ", ")). They are part of macOS, and an update puts them back.", fix: .update))
        let wrong = facts.parts + facts.broken
        items.append(wrong.isEmpty
            ? Item(id: "parts", name: "Homeport's own tools", state: .there, words: "All inside the app: what reads, builds and unpacks games.", fix: nil)
            : Item(id: "parts", name: "Homeport's own tools", state: .missing, words: "\(facts.parts.isEmpty ? "These do not start" : "Not found in the app"): \(wrong.prefix(4).map { ($0 as NSString).lastPathComponent }.joined(separator: ", "))\(wrong.count > 4 ? " and \(wrong.count - 4) more" : ""). A fresh copy of Homeport has them.", fix: .homeport))
        if let free = facts.free {
            let state: State = free < Self.small ? .missing : free < Self.roomy ? .note : .there
            items.append(Item(id: "disk", name: "Free disk space", state: state, words: "\(gigabytes(free)) free. " + (state == .missing ? "Homeport needs at least \(gigabytes(Self.small)) to work in." : "While a game is made, it can take a few times its own size."), fix: state == .there ? nil : .storage))
        } else { items.append(Item(id: "disk", name: "Free disk space", state: .note, words: "The disk with your games did not say how much is free.", fix: .storage)) }
        let little = facts.memory < 8 << 30
        items.append(Item(id: "memory", name: "Memory", state: little ? .note : .there, words: "\(facts.memory >> 30) GB. " + (little ? "Large games may be slow. Closing other apps helps." : "Enough for these games."), fix: little ? .activity : nil))
        items.append(facts.controllers.isEmpty
            ? Item(id: "controllers", name: "Controllers", state: .note, words: "None seen. You can play without one. To use one, connect it by cable or Bluetooth.", fix: .bluetooth)
            : Item(id: "controllers", name: "Controllers", state: .there, words: facts.controllers.joined(separator: ", ") + ".", fix: nil))
        self.items = items
    }

    // -- Looking

    static func number(_ name: String) -> Int32 {
        var value: Int32 = 0, size = MemoryLayout<Int32>.size
        return sysctlbyname(name, &value, &size, nil, 0) == 0 ? value : 0
    }
    static var chip: String {
        var size = 0
        guard sysctlbyname("machdep.cpu.brand_string", nil, &size, nil, 0) == 0, size > 1 else { return "" }
        var text = [CChar](repeating: 0, count: size)
        return sysctlbyname("machdep.cpu.brand_string", &text, &size, nil, 0) == 0 ? String(cString: text) : ""
    }

    /// The same places in the same order as find_tool in app/make_game.py.
    static func missingTools(_ parts: URL, _ environment: [String: String] = ProcessInfo.processInfo.environment) -> [String] {
        let folders = (environment["HOMEPORT_TOOLS"] ?? "").split(separator: ":").map(String.init) + [parts.appendingPathComponent("tools").path, parts.appendingPathComponent("bin").path]
        return systemTools.filter { name, usual in
            if let named = environment["HOMEPORT_TOOL_\(name.uppercased())"], !named.isEmpty { return !program(named) }
            return !(folders.map { "\($0)/\(name)" } + [usual]).contains(where: program)
        }.keys.sorted()
    }
    static func missingParts(_ parts: URL) -> [String] {
        programs.filter { !program(parts.appendingPathComponent($0).path) } + files.filter { !FileManager.default.fileExists(atPath: parts.appendingPathComponent($0).path) }
    }
    private static func program(_ path: String) -> Bool {
        var folder: ObjCBool = false
        return FileManager.default.fileExists(atPath: path, isDirectory: &folder) && !folder.boolValue && FileManager.default.isExecutableFile(atPath: path)
    }

    static func free(_ places: [URL]) -> Int64? {
        places.compactMap { place in
            var there = place.standardizedFileURL
            while !FileManager.default.fileExists(atPath: there.path), there.path != "/" { there.deleteLastPathComponent() } // the folder is made with the first game
            let room = try? there.resourceValues(forKeys: [.volumeAvailableCapacityForImportantUsageKey, .volumeAvailableCapacityKey])
            let most = max(room?.volumeAvailableCapacityForImportantUsage ?? 0, Int64(room?.volumeAvailableCapacity ?? 0)) // the first is 0 on disks of other kinds
            return room?.volumeAvailableCapacity == nil ? nil : most
        }.min()
    }

    /// Whether a program of ours can run on this Mac at all, not only that its file is there.
    private static func starts(_ program: URL, _ arguments: [String]) -> Bool {
        let process = Process()
        process.executableURL = program
        process.arguments = arguments
        process.environment = ["PATH": "/usr/bin:/bin", "TMPDIR": NSTemporaryDirectory()]
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        guard (try? process.run()) != nil else { return false }
        let late = DispatchWorkItem { process.terminate() }
        DispatchQueue.global().asyncAfter(deadline: .now() + 20, execute: late)
        process.waitUntilExit()
        late.cancel()
        return process.terminationStatus == 0
    }

    /// The oldest macOS that this Homeport starts on, which app/build.sh writes down.
    static let least = Bundle.main.object(forInfoDictionaryKey: "LSMinimumSystemVersion") as? String ?? "27.0"

    /// Takes a moment, so not on the main thread.
    static func facts(parts: URL, folder: URL, controllers: [String]) -> Facts {
        var facts = Facts()
        let numbers = least.split(separator: ".").compactMap { Int($0) }
        if !numbers.isEmpty { facts.least = numbers }
        facts.silicon = number("hw.optional.arm64") == 1
        facts.chip = chip
        facts.memory = ProcessInfo.processInfo.physicalMemory
        facts.free = free([folder, FileManager.default.temporaryDirectory])
        facts.tools = missingTools(parts)
        facts.parts = missingParts(parts)
        facts.broken = [("python/bin/python3", ["-I", "-B", "-c", "import json, hashlib, zipfile"]), ("compiler/bin/clang", ["--version"]), ("compiler/bin/ld64.lld", ["--version"])]
            .filter { !facts.parts.contains($0.0) && !starts(parts.appendingPathComponent($0.0), $0.1) }.map(\.0)
        facts.controllers = controllers
        return facts
    }

    @MainActor static var controllers: [String] { GCController.controllers().map { $0.vendorName ?? "A controller" } }

    /// `Homeport --check-mac [--json]`: the same without a window. Ends with 1 when something is missing.
    @MainActor static func command(_ arguments: [String]) -> Never {
        let parts = Bundle.main.resourceURL!.appendingPathComponent("parts")
        let folder = UserDefaults.standard.string(forKey: "folder").map { URL(fileURLWithPath: $0) } ?? FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Applications")
        _ = controllers
        RunLoop.main.run(until: Date().addingTimeInterval(0.7)) // controllers are announced one by one
        let found = MacCheck(facts(parts: parts, folder: folder, controllers: controllers))
        if arguments.contains("--json") {
            struct Page: Encodable { let ready: Bool, items: [Item] }
            let writer = JSONEncoder()
            writer.outputFormatting = [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes]
            print(String(decoding: (try? writer.encode(Page(ready: found.missing.isEmpty, items: found.items))) ?? Data(), as: UTF8.self))
        } else { print(found.text) }
        exit(found.missing.isEmpty ? 0 : 1)
    }
}

/// The last look at this Mac, for the window.
@MainActor final class MacLook: ObservableObject {
    @Published private(set) var found: MacCheck?
    @Published private(set) var looking = false
    private let library: Library

    init(_ library: Library, found: MacCheck? = nil) {
        self.library = library
        self.found = found
    }

    func look() async {
        guard !looking else { return }
        looking = true
        let parts = library.parts, folder = library.folder, controllers = MacCheck.controllers
        found = await Task.detached { MacCheck(MacCheck.facts(parts: parts, folder: folder, controllers: controllers)) }.value
        looking = false
    }
}
