@objc class SwiftBrain {
    @objc static func doubleValue(_ x: Int) -> Int {
        return x * 2
    }

    @objc func tag(text: String) -> String {
        return "[Swift:" + text + "]"
    }
}

func runMixedDemo() -> String {
    let eng = ObjCGreeter.engineName()
    let g = ObjCGreeter()
    let hello = g.greet(name: "Swift")
    let sum = g.addA(19, b: 23)
    let rt = g.roundTrip(text: "roundtrip")
    return eng + " | " + hello + " | sum=\(sum) | " + rt
}
