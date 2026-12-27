import Foundation

@_cdecl("container_version_line")
public func container_version_line(
    _ appName: UnsafePointer<CChar>,
    _ outBuf: UnsafeMutablePointer<CChar>,
    _ outCap: Int
) -> Int {
    guard outCap > 0 else { return 0 }
    let line = ReleaseVersion.singleLine(appName: String(cString: appName))
    let bytes = Array(line.utf8)
    let n = min(bytes.count, outCap - 1)
    for i in 0..<n {
        outBuf[i] = CChar(bitPattern: bytes[i])
    }
    outBuf[n] = 0
    return n
}
