package com.smartiot.ledsnakerope

data class ColorSlot(
    var name: String,
    var hex: String,
    var pin: Int = 0
)

data class GameConfig(
    var numColors: Int = 3,
    var ledCount: Int = 60,
    var brightness: Int = 150,
    var reverseStrip: Int = 0,
    var endlessMode: Int = 0,
    var startLen: Int = 12,
    var stepMs: Int = 240,
    var missPenalty: Int = 1,
    var powerUps: Int = 1,
    var ledPin: Int = 4,
    var colorOrder: Int = 0,
    var buzzerPin: Int = 5,
    var colors: MutableList<ColorSlot> = mutableListOf(
        ColorSlot("Blue", "#0066FF", 0),
        ColorSlot("Green", "#00E64D", 1),
        ColorSlot("Red", "#FF1A3C", 3),
        ColorSlot("Yellow", "#FFCC00", 6),
        ColorSlot("Purple", "#B800FF", 7)
    )
)

data class GameStatus(
    val state: String = "OFFLINE",
    val wave: Int = 1,
    val endless: Boolean = false,
    val score: Int = 0,
    val best: Int = 0,
    val left: Int = 0,
    val eventType: String = "NONE",
    val eventSeq: Long = 0L,
    val strip: List<Int> = emptyList()
)

object ColorPresets {
    val list = listOf(
        "Blue" to "#0066FF",
        "Green" to "#00E64D",
        "Red" to "#FF1A3C",
        "Yellow" to "#FFCC00",
        "White" to "#FFFFFF",
        "Orange" to "#FF6600",
        "Purple" to "#B800FF",
        "Cyan" to "#00E5FF",
        "Pink" to "#FF2AA5"
    )
}
