import Foundation

@_cdecl("swift_greet")
public func swiftGreet(
    _ name: UnsafePointer<CChar>,
    _ out: UnsafeMutablePointer<CChar>,
    _ outCap: Int64
) -> Int64 {
    let who = String(cString: name)
    let formatter = ISO8601DateFormatter()
    formatter.formatOptions = [.withInternetDateTime]
    let stamp = formatter.string(from: Date())
    let host = ProcessInfo.processInfo.hostName
    let msg = "hello \(who) from Swift+Foundation on \(host) @ \(stamp)"
    let bytes = Array(msg.utf8CString)
    let cap = Int(outCap)
    if cap <= 0 {
        return -1
    }
    let copyCount = min(bytes.count, cap)
    for i in 0..<(copyCount - 1) {
        out[i] = bytes[i]
    }
    out[copyCount - 1] = 0
    return Int64(bytes.count - 1)
}

@_cdecl("swift_hypot")
public func swiftHypot(_ a: Double, _ b: Double) -> Double {
    return Foundation.sqrt(a * a + b * b)
}

@_cdecl("swift_point_stats")
public func swiftPointStats(
    _ pts: UnsafePointer<SwiftPoint>,
    _ count: Int64,
    _ out: UnsafeMutablePointer<SwiftStats>
) -> Int64 {
    if count <= 0 {
        out.pointee = SwiftStats(mean_x: 0.0, mean_y: 0.0, max_dist: 0.0, count: 0)
        return 0
    }
    let n = Int(count)
    var sx = 0.0
    var sy = 0.0
    var maxDist = 0.0
    for i in 0..<n {
        let p = pts[i]
        sx += p.x
        sy += p.y
        let d = Foundation.sqrt(p.x * p.x + p.y * p.y)
        if d > maxDist {
            maxDist = d
        }
    }
    let inv = 1.0 / Double(n)
    out.pointee = SwiftStats(
        mean_x: sx * inv,
        mean_y: sy * inv,
        max_dist: maxDist,
        count: count
    )
    return count
}
