import Foundation

/// How much of this Mac the making of a game may take: the player's two settings. Maker.swift hands them to make_game.py, where peel.py
/// and build_code.py read them and look at them once more. A number that is the usual one, or that makes no sense, is not kept.
struct Workload: Equatable {
    static let leastMemory = 512, memoryKey = "peelMemory", jobsKey = "buildJobs" // memory is in MB
    static let memoryName = "HOMEPORT_PEEL_MEMORY", jobsName = "HOMEPORT_JOBS"

    let mostMemory: Int, usualMemory: Int, cores: Int
    private var ownMemory: Int?, ownJobs: Int?

    init(_ store: UserDefaults, physical: UInt64 = ProcessInfo.processInfo.physicalMemory, cores: Int = ProcessInfo.processInfo.processorCount) {
        mostMemory = max(Self.leastMemory, Int(min(physical, 64 << 30) >> 20))
        usualMemory = max(Self.leastMemory, min(max(mostMemory / 4096 * 1024, 4096), mostMemory / 2)) // large repacks need 2 to 3 GB
        self.cores = max(1, cores)
        if let kept = store.object(forKey: Self.memoryKey) as? Int { memory = kept }
        if let kept = store.object(forKey: Self.jobsKey) as? Int { jobs = kept }
    }

    /// What one tool may take while it opens a package.
    var memory: Int {
        get { ownMemory ?? usualMemory }
        set { let fits = min(max(newValue, Self.leastMemory), mostMemory); ownMemory = fits == usualMemory ? nil : fits }
    }
    /// How many compilers run at once. Usually two cores are left to the player.
    var jobs: Int {
        get { ownJobs ?? usualJobs }
        set { let fits = min(max(newValue, 1), cores); ownJobs = fits == usualJobs ? nil : fits }
    }
    var usualJobs: Int { max(1, cores - 2) }

    /// What the window offers, with the most that this Mac has and a number that was set by hand.
    var memories: [Int] {
        let steps = [512, 1024, 2048, 3072, 4096, 6144, 8192, 12288, 16384, 24576, 32768, 49152].filter { $0 < mostMemory }
        return Set(steps + [mostMemory, memory]).sorted()
    }
    static func words(_ memory: Int) -> String {
        memory < 1024 ? "\(memory) MB" : memory % 1024 == 0 ? "\(memory / 1024) GB" : String(format: "%.1f GB", Double(memory) / 1024)
    }

    func keep(in store: UserDefaults) {
        for (key, own) in [(Self.memoryKey, ownMemory), (Self.jobsKey, ownJobs)] {
            if let own { store.set(own, forKey: key) } else { store.removeObject(forKey: key) }
        }
    }

    /// Only what the player has set: without it peel.py and build_code.py do what is usual.
    var environment: [String: String] {
        var out: [String: String] = [:]
        if let ownMemory { out[Self.memoryName] = String(ownMemory) }
        if let ownJobs { out[Self.jobsName] = String(ownJobs) }
        return out
    }
}
