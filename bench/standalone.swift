import Foundation

struct SwiftPoint {
    var x: Double
    var y: Double
}

struct SwiftStats {
    var meanX: Double
    var meanY: Double
    var maxDist: Double
    var count: Int64
}

func swiftGreet(_ who: String) -> String {
    let formatter = ISO8601DateFormatter()
    formatter.formatOptions = [.withInternetDateTime]
    let stamp = formatter.string(from: Date())
    let host = ProcessInfo.processInfo.hostName
    return "hello \(who) from Swift+Foundation on \(host) @ \(stamp)"
}

func swiftHypot(_ a: Double, _ b: Double) -> Double {
    return Foundation.sqrt(a * a + b * b)
}

func swiftPointStats(_ pts: [SwiftPoint]) -> SwiftStats {
    if pts.isEmpty {
        return SwiftStats(meanX: 0.0, meanY: 0.0, maxDist: 0.0, count: 0)
    }
    var sx = 0.0
    var sy = 0.0
    var maxDist = 0.0
    for p in pts {
        sx += p.x
        sy += p.y
        let d = Foundation.sqrt(p.x * p.x + p.y * p.y)
        if d > maxDist {
            maxDist = d
        }
    }
    let inv = 1.0 / Double(pts.count)
    return SwiftStats(meanX: sx * inv, meanY: sy * inv, maxDist: maxDist, count: Int64(pts.count))
}

let msg = swiftGreet("Swift")
let h = swiftHypot(3.0, 4.0)
let st = swiftPointStats([
    SwiftPoint(x: 0.0, y: 0.0),
    SwiftPoint(x: 3.0, y: 4.0),
    SwiftPoint(x: 6.0, y: 8.0),
])
print("OK: \(msg)")
print(String(format: "OK: swift_hypot(3, 4) = %.1f", h))
print(String(format: "OK: swift_point_stats count=%lld mean=(%.1f, %.1f) max=%.1f", st.count, st.meanX, st.meanY, st.maxDist))
