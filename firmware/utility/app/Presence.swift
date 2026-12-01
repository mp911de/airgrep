struct Presence {
    private(set) var left = false

    mutating func isOver(ended: Bool, asked: Bool, listed: Bool, held: Bool) -> Bool {
        left = ended && (left || asked || !listed)
        return left && !held
    }
}
