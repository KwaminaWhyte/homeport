import AppKit
import CoreImage

/// The picture that was taken when a game's app was made, in the three ways that the window shows it: whole on the game's own page, small in
/// lists, and blurred behind the window. They are read beside the main thread. Who asks before one is ready waits for that one only.
/// The disk is looked at when the library is read, not each time that something is drawn.
@MainActor final class GamePictures {
    private struct Small: @unchecked Sendable { let list: NSImage, behind: NSImage }
    /// One thing that is worked out on another thread, once. Only the main thread asks for it.
    @MainActor private final class Later<Value> {
        private final class Box: @unchecked Sendable { var value: Value? } // written before the work ends, read after it
        private let box = Box()
        private var work: DispatchWorkItem? // may be waited for only once, and is gone then
        init(_ make: @escaping @Sendable () -> Value?) {
            let new = DispatchWorkItem { [box] in box.value = make() }
            work = new
            DispatchQueue.global(qos: .userInitiated).async(execute: new)
        }
        var ready: Value? {
            work?.wait()
            work = nil
            return box.value
        }
    }
    private struct Known { let file: URL, date: Date, small: Later<Small> }
    private var known: [String: Known] = [:]
    private var whole: [(id: String, picture: Later<NSImage>)] = [] // the last ones asked for: a whole picture takes a few MB
    nonisolated static let most = 6, listed = 640 // pixels: a card is at most 280 points wide

    /// True when a picture came, changed or went.
    func look(_ apps: [String: URL]) -> Bool {
        var now: [String: Known] = [:], changed = false
        for (id, app) in apps {
            let file = app.appendingPathComponent("Contents/Resources/picture.png")
            guard let date = (try? FileManager.default.attributesOfItem(atPath: file.path))?[.modificationDate] as? Date else { continue }
            if let old = known[id], old.file == file, old.date == date { now[id] = old; continue }
            now[id] = Known(file: file, date: date, small: Later { Self.small(file) })
            whole.removeAll { $0.id == id }
            changed = true
        }
        if now.count != known.count { changed = true }
        known = now
        return changed
    }

    func list(_ id: String) -> NSImage? { known[id]?.small.ready?.list }
    func behind(_ id: String) -> NSImage? { known[id]?.small.ready?.behind }
    func picture(_ id: String) -> NSImage? { later(id)?.ready }
    /// The player is about to look at this one.
    func prepare(_ id: String) { _ = later(id) }

    private func later(_ id: String) -> Later<NSImage>? {
        guard let file = known[id]?.file else { return nil }
        if let at = whole.firstIndex(where: { $0.id == id }) {
            let one = whole.remove(at: at)
            whole.append(one)
            return one.picture
        }
        let new = Later<NSImage> { Self.read(file, nil).map { NSImage(cgImage: $0, size: CGSize(width: $0.width, height: $0.height)) } }
        whole.append((id, new))
        if whole.count > Self.most { whole.removeFirst() }
        return new
    }

    /// Unpacked here and now, or the main thread would do it when it is drawn.
    private nonisolated static func read(_ file: URL, _ most: Int?) -> CGImage? {
        guard let source = CGImageSourceCreateWithURL(file as CFURL, nil) else { return nil }
        guard let most else { return CGImageSourceCreateImageAtIndex(source, 0, [kCGImageSourceShouldCacheImmediately: true] as CFDictionary) }
        let how: [CFString: Any] = [kCGImageSourceCreateThumbnailFromImageAlways: true, kCGImageSourceThumbnailMaxPixelSize: most, kCGImageSourceShouldCacheImmediately: true]
        return CGImageSourceCreateThumbnailAtIndex(source, 0, how as CFDictionary)
    }

    private nonisolated static let painter = CIContext()
    private nonisolated static func small(_ file: URL) -> Small? {
        guard let list = read(file, listed) else { return nil }
        let place = CGRect(x: 0, y: 0, width: 96, height: 72)
        let little = CIImage(cgImage: list).transformed(by: CGAffineTransform(scaleX: place.width / CGFloat(list.width), y: place.height / CGFloat(list.height)))
        guard let soft = painter.createCGImage(little.clampedToExtent().applyingGaussianBlur(sigma: 9), from: place) else { return nil }
        return Small(list: NSImage(cgImage: list, size: CGSize(width: list.width, height: list.height)), behind: NSImage(cgImage: soft, size: place.size))
    }
}
