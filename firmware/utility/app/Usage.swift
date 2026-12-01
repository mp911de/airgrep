enum Usage: Int, CaseIterable {
    case low = 1, raised, high

    static let lowLimit = 50, raisedLimit = 80

    init(percent: Int) {
        self = percent <= Self.lowLimit ? .low : percent <= Self.raisedLimit ? .raised : .high
    }

    static func percent(free: UInt32, of total: UInt32) -> Int {
        total == 0 ? 0 : Int((UInt64(total - min(free, total)) * 100 + UInt64(total) / 2) / UInt64(total))
    }
}
