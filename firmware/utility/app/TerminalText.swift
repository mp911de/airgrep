/// What a terminal shows of the bytes a console sends: the text, with the line under the cursor
/// edited by the escape sequences of the firmware's line editor. Colours are dropped.
struct TerminalText {
    static let defaultColumns = 120
    /// A control sequence has a few numbers. What an endless one sends beyond this is dropped.
    static let parametersKept = 32
    /// Finished lines beyond this are dropped from the top, a part of them at a time.
    static let kept = 5000, dropped = 1000

    private(set) var finishedLines: [String] = []
    /// Counts the times lines were dropped, after which a line is not where it was.
    private(set) var drops = 0
    private(set) var cursorLine: [Character] = []
    private(set) var cursorColumn = 0
    private var state = State.text
    private var parameters = ""
    private var incompleteCharacter: [UInt8] = []

    private enum State { case text, escape, sequence }

    var text: String { finishedLines.map { $0 + "\n" }.joined() + String(cursorLine) }

    /// Forgets everything printed. A line is not where it was, as after a drop.
    mutating func clear() {
        finishedLines = []
        cursorLine = []
        cursorColumn = 0
        state = .text
        parameters = ""
        incompleteCharacter = []
        drops += 1
    }

    /// Takes what the device sent and returns what a terminal answers, which is empty unless it was asked.
    mutating func feed(_ bytes: [UInt8], columns: Int = Self.defaultColumns) -> [UInt8] {
        let columns = max(columns, 1)
        var answer: [UInt8] = []
        for byte in bytes {
            switch state {
            case .escape:
                state = byte == UInt8(ascii: "[") ? .sequence : .text
                parameters = ""
            case .sequence:
                if byte == 0x1B {
                    state = .escape
                    parameters = ""
                } else if (0x40...0x7E).contains(byte) {
                    answer += control(Character(UnicodeScalar(byte)), columns: columns)
                    state = .text
                } else if parameters.count < Self.parametersKept {
                    parameters.append(Character(UnicodeScalar(byte)))
                }
            case .text:
                plain(byte)
            }
        }
        return answer
    }

    private mutating func flushIncompleteCharacter() {
        guard !incompleteCharacter.isEmpty else { return }
        for character in String(decoding: incompleteCharacter, as: UTF8.self) { put(character) }
        incompleteCharacter = []
    }

    private mutating func plain(_ byte: UInt8) {
        if byte < 0x20 {
            flushIncompleteCharacter()
        }
        switch byte {
        case 0x1B:
            state = .escape
        case UInt8(ascii: "\r"):
            cursorColumn = 0
        case UInt8(ascii: "\n"):
            leaveLine()
        case 0x08:
            cursorColumn = max(0, cursorColumn - 1)
        case UInt8(ascii: "\t"):
            cursorColumn = (cursorColumn / 8 + 1) * 8
        case 0x20...:
            incompleteCharacter.append(byte)
            // A character of UTF-8 is complete when its bytes decode without a replacement.
            let decoded = String(decoding: incompleteCharacter, as: UTF8.self)
            if byte < 0x80 || !decoded.unicodeScalars.contains("\u{FFFD}") || incompleteCharacter.count >= 4 {
                for character in decoded { put(character) }
                incompleteCharacter = []
            }
        default:
            break
        }
    }

    private mutating func leaveLine() {
        finishedLines.append(String(cursorLine))
        cursorLine = []
        cursorColumn = 0
        if finishedLines.count > Self.kept {
            finishedLines.removeFirst(Self.dropped)
            drops += 1
        }
    }

    private mutating func put(_ character: Character) {
        if cursorColumn > cursorLine.count {
            cursorLine += [Character](repeating: " ", count: cursorColumn - cursorLine.count)
        }
        if cursorColumn < cursorLine.count {
            cursorLine[cursorColumn] = character
        } else {
            cursorLine.append(character)
        }
        cursorColumn += 1
    }

    /// A control sequence by its last character, with the numbers before it.
    private mutating func control(_ final: Character, columns: Int) -> [UInt8] {
        let numbers = parameters.split(separator: ";").map { part in
            max(Int(part) ?? (part.allSatisfy(\.isNumber) ? Int.max : 0), 0)
        }
        let count = min(max(numbers.first ?? 1, 1), columns)
        switch final {
        case "C": cursorColumn = min(cursorColumn + count, columns - 1)
        case "D": cursorColumn = max(cursorColumn - count, 0)
        case "G": cursorColumn = count - 1
        case "K":
            switch numbers.first ?? 0 {
            case 0: cursorLine.removeSubrange(min(cursorColumn, cursorLine.count)...)
            case 1: cursorLine.replaceSubrange(..<min(cursorColumn, cursorLine.count), with: [Character](repeating: " ", count: min(cursorColumn, cursorLine.count)))
            default: cursorLine = []
            }
        case "J" where numbers.first == 2:
            // A cleared screen keeps what scrolled off it. Here everything printed has.
            if !cursorLine.isEmpty { leaveLine() }
        case "n" where numbers.first == 6:
            // The line editor learns the width by moving far right and asking where the cursor is.
            return Array("\u{1B}[1;\(cursorColumn + 1)R".utf8)
        default: break
        }
        return []
    }
}
