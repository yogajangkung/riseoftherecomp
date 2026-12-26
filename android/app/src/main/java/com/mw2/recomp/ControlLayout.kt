package com.mw2.recomp

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import kotlin.math.abs

/** What a control does when it is touched. */
enum class ControlKind {
    /** A round button that holds one of the pad's bits while it is down. */
    BUTTON,

    /** A round button that holds a trigger down (0..255). */
    TRIGGER,

    /** Four-way pad: the bit depends on which quarter is touched. */
    DPAD,

    /** The left stick: a base with a knob that follows the finger. */
    STICK,

    /**
     * The look area: the half of the screen its centre is in, where
     * dragging turns the view. It has no size; moved across the middle in
     * the editor it becomes the other half, for a left-handed player.
     */
    LOOK,
}

/**
 * One thing on screen. Positions are fractions of the window so a layout
 * made on one phone still makes sense on another, and sizes are in
 * density-independent pixels so a button is the same size in millimetres on
 * every screen.
 */
data class ControlElement(
    val id: String,
    val kind: ControlKind,
    /** The pad bit (BUTTON), or which trigger (TRIGGER: 0 left, 1 right). */
    val value: Int,
    val label: String,
    var xFrac: Float,
    var yFrac: Float,
    var sizeDp: Float,
    var alpha: Float = 0.45f,
    var visible: Boolean = true,
    /** Tap to hold, tap again to let go. For aiming down sights and crouch. */
    var toggle: Boolean = false,
) {
    /**
     * Whether it has a size and an opacity to set. The look area has neither:
     * it is half the screen and is not drawn in play, so the editor shows
     * only its outline, at a fixed brightness.
     */
    val adjustable: Boolean get() = kind != ControlKind.LOOK
}

/** The window the controls stand in, in dp, and how much of its left and right the camera's cutout takes. */
data class ControlScreen(val width: Float, val height: Float, val left: Float = 0f, val right: Float = 0f)

/**
 * The whole on-screen pad: what it is, where it came from, and how it is
 * kept. Saved as json in the app's own folder, so a layout survives an
 * update, and one bad file never stops the game starting -- it falls back to
 * the defaults instead.
 */
class ControlLayout private constructor(val elements: MutableList<ControlElement>) {

    /** The screen the controls were last arranged for (Rise of the Tomb Raider's: [arranged]), or null. */
    private var screen: ControlScreen? = null
    /** The player moved or resized something: the places are theirs, and a change of screen leaves them. */
    private var custom = false

    fun find(id: String): ControlElement? = elements.firstOrNull { it.id == id }

    /** What a reset goes back to: arranged for this screen where one is known. */
    private fun fresh(): ControlLayout = screen?.let { arranged(it) } ?: defaults()

    /** Puts every control where [screen] wants it, unless the player has placed them; what they show and do is kept. */
    fun fit(screen: ControlScreen) {
        if (this.screen == screen) return
        if (this.screen != null) custom = moved()
        this.screen = screen
        if (custom) return
        for (place in arranged(screen).elements) find(place.id)?.let {
            it.xFrac = place.xFrac
            it.yFrac = place.yFrac
            it.sizeDp = place.sizeDp
        }
    }

    /** Whether a place or a size is not the arrangement's. */
    private fun moved(): Boolean {
        val arranged = screen?.let { arranged(it) } ?: return custom
        return elements.any { element ->
            val place = arranged.find(element.id) ?: return@any false
            abs(place.xFrac - element.xFrac) > 0.002f || abs(place.yFrac - element.yFrac) > 0.002f || abs(place.sizeDp - element.sizeDp) > 0.5f
        }
    }

    fun resetAll() {
        val fresh = fresh()
        elements.clear()
        elements.addAll(fresh.elements)
    }

    fun reset(id: String) {
        val fresh = fresh().find(id) ?: return
        val index = elements.indexOfFirst { it.id == id }
        if (index >= 0) elements[index] = fresh
    }

    fun toJson(): String {
        val array = JSONArray()
        for (element in elements) {
            val item = JSONObject()
            item.put("id", element.id)
            item.put("x", element.xFrac.toDouble())
            item.put("y", element.yFrac.toDouble())
            item.put("size", element.sizeDp.toDouble())
            item.put("alpha", element.alpha.toDouble())
            item.put("visible", element.visible)
            item.put("toggle", element.toggle)
            array.put(item)
        }
        val root = JSONObject()
        root.put("version", FORMAT_VERSION)
        root.put("custom", moved())
        root.put("elements", array)
        return root.toString(2)
    }

    fun save(context: Context) {
        try {
            val file = File(context.filesDir, FILE_NAME)
            // Written beside and moved into place: a layout being saved as
            // the process is killed must not leave a half-written file that
            // the next start cannot read.
            val temporary = File(context.filesDir, "$FILE_NAME.part")
            temporary.writeText(toJson())
            if (!temporary.renameTo(file)) {
                file.writeText(toJson())
                temporary.delete()
            }
        } catch (_: Throwable) {
            // A layout that cannot be saved is a small loss; crashing over
            // it would be a large one.
        }
    }

    companion object {
        private const val FILE_NAME = "controls.json"
        private const val FORMAT_VERSION = 4

        /** The sizes the editor lets a button, a stick or the D-pad have. */
        const val MIN_SIZE_DP = 36f
        const val MAX_SIZE_DP = 200f

        fun load(context: Context): ControlLayout {
            val layout = if (Title.isRottr) arranged(TYPICAL) else defaults()
            val file = File(context.filesDir, FILE_NAME)
            if (!file.exists()) return layout
            try {
                val root = JSONObject(file.readText())
                val version = root.optInt("version", 1)
                if (version < 2) {
                    // Automatically upgrade to authentic dual joystick layout
                    try { file.delete() } catch (_: Throwable) {}
                    return layout
                }
                // Places from before the controls were arranged for the screen are not the player's to keep.
                val places = !Title.isRottr || (version >= 4 && root.optBoolean("custom"))
                layout.custom = Title.isRottr && places
                val array = root.optJSONArray("elements") ?: return layout
                for (i in 0 until array.length()) {
                    val item = array.optJSONObject(i) ?: continue
                    // Only what the app still knows about: an element dropped
                    // in a later version is ignored rather than resurrected,
                    // and a new one keeps its default.
                    val element = layout.find(item.optString("id")) ?: continue
                    if (places) {
                        element.xFrac = item.optDouble("x", element.xFrac.toDouble())
                            .toFloat().coerceIn(0.02f, 0.98f)
                        element.yFrac = item.optDouble("y", element.yFrac.toDouble())
                            .toFloat().coerceIn(0.02f, 0.98f)
                        element.sizeDp = item.optDouble("size", element.sizeDp.toDouble())
                            .toFloat().coerceIn(32f, 900f)
                    }
                    element.alpha = item.optDouble("alpha", element.alpha.toDouble())
                        .toFloat().coerceIn(0.05f, 1f)
                    if (version >= 4 || !Title.isRottr) element.visible = item.optBoolean("visible", element.visible)
                    element.toggle = item.optBoolean("toggle", element.toggle)
                }
                // A layout from before the look area turned the view by an
                // angle keeps where the player put everything, but not the
                // right stick it was saved with: that stick was there
                // because every layout began with it, in the middle of the
                // look area. It can be shown again in the editor.
                if (version < 3 && !Title.isRottr) layout.find("right_stick")?.visible = false
            } catch (_: Throwable) {
                return if (Title.isRottr) arranged(TYPICAL) else defaults()
            }
            return layout
        }

        /** Until the view has a size: a 20:9 phone. */
        private val TYPICAL = ControlScreen(832f, 384f)

        /**
         * Rise of the Tomb Raider's controls: both sticks under the thumbs,
         * the face buttons above the right one, the triggers over each side.
         * Every place is a distance from an edge or a corner, in units that
         * grow with the screen's own height (a unit is 1 dp on a screen
         * 384 dp high), so a wide phone gets more free middle and not a
         * stretched pad, and a tablet or an open fold has the whole pad at
         * the thumbs and not half of it at the top. The side with the
         * camera's cutout starts after it.
         */
        fun arranged(screen: ControlScreen): ControlLayout {
            val unit = minOf(screen.height / 384f, (screen.width - screen.left - screen.right) / 640f, 1.35f)
            val layout = defaults()
            fun put(id: String, x: Float, y: Float, size: Float, label: String? = null) {
                val index = layout.elements.indexOfFirst { it.id == id }
                val old = layout.elements[index]
                layout.elements[index] = old.copy(
                    label = label ?: old.label, xFrac = x / screen.width, yFrac = y / screen.height, sizeDp = size * unit, visible = id != "talk",
                )
            }
            fun left(units: Float) = screen.left + units * unit
            fun right(units: Float) = screen.width - screen.right - units * unit
            fun up(units: Float) = screen.height - units * unit
            // From the bottom, as the thumbs are; 384 units is a phone's top edge.
            val shoulders = 332f
            put("lt", left(52f), up(shoulders), 74f)
            put("lb", left(132f), up(shoulders + 8f), 54f)
            put("rt", right(52f), up(shoulders), 74f)
            put("rb", right(132f), up(shoulders + 8f), 54f)
            put("dpad", left(84f), up(234f), 104f)
            put("stick", left(98f), up(94f), 138f)
            put("l3", left(202f), up(40f), 46f, "L3")
            put("right_stick", right(222f), up(84f), 124f)
            put("r3", right(126f), up(36f), 46f, "R3")
            put("a", right(84f), up(112f), 56f)
            put("b", right(38f), up(160f), 56f)
            put("x", right(130f), up(160f), 56f)
            put("y", right(84f), up(208f), 56f)
            val middle = (screen.left + screen.width - screen.right) / 2f
            val top = 28f * unit
            put("back", middle - 46f * unit, top, 42f)
            put("talk", middle, top, 42f)
            put("start", middle + 46f * unit, top, 42f)
            layout.screen = screen
            return layout
        }

        /**
         * Where everything starts. Thumbs reach the bottom corners, so
         * movement and aiming live there; the face buttons sit above the
         * right thumb in the diamond a controller has, because that is the
         * shape the muscle memory of anyone who played this game has.
         */
        fun defaults(): ControlLayout = ControlLayout(
            mutableListOf(
                // The whole right half is the look area, under the buttons:
                // it is hit-tested last, so a finger that lands on a button
                // presses the button and a finger anywhere else turns the view.
                ControlElement("look", ControlKind.LOOK, 0, "Look", 0.75f, 0.5f, 560f, 0.0f),

                // Left Stick (LS) - Movement
                ControlElement("stick", ControlKind.STICK, 0, "LS", 0.14f, 0.72f, 150f, 0.40f),
                // Right Stick (RS) - a stick to look with, for whoever
                // wants one. Hidden: the look area turns the view by the
                // finger's own movement, and a stick in the middle of it
                // took the thumb's place.
                ControlElement("right_stick", ControlKind.STICK, 1, "RS", 0.72f, 0.74f, 145f, 0.40f, visible = false),

                ControlElement("dpad", ControlKind.DPAD, 0, "D-pad", 0.10f, 0.28f, 120f, 0.40f),

                // Face buttons, in the diamond, with the look area's side of
                // the screen kept clear of overlaps: on a 16:9 phone 360 dp
                // high B ran off the edge, A lay over Melee and Fire over
                // RB (ControlLayoutTest has the screens).
                ControlElement("a", ControlKind.BUTTON, NativeBridge.A, "A", 0.888f, 0.78f, 62f),
                ControlElement("b", ControlKind.BUTTON, NativeBridge.B, "B", 0.948f, 0.63f, 62f),
                ControlElement("x", ControlKind.BUTTON, NativeBridge.X, "X", 0.828f, 0.63f, 62f),
                ControlElement("y", ControlKind.BUTTON, NativeBridge.Y, "Y", 0.888f, 0.48f, 62f),

                // Fire and aim, where a phone's index fingers already are.
                ControlElement("rt", ControlKind.TRIGGER, 1, "Fire", 0.928f, 0.18f, 86f, 0.45f),
                ControlElement("lt", ControlKind.TRIGGER, 0, "Aim", 0.055f, 0.18f, 86f, 0.45f, toggle = true),
                ControlElement("rb", ControlKind.BUTTON, NativeBridge.RB, "RB", 0.805f, 0.18f, 60f),
                ControlElement("lb", ControlKind.BUTTON, NativeBridge.LB, "LB", 0.155f, 0.18f, 60f),

                // Sprint and melee: the stick clicks
                ControlElement("l3", ControlKind.BUTTON, NativeBridge.L3, "Run", 0.285f, 0.83f, 56f),
                ControlElement("r3", ControlKind.BUTTON, NativeBridge.R3, "Melee", 0.80f, 0.90f, 56f),

                ControlElement("start", ControlKind.BUTTON, NativeBridge.START, "Start", 0.58f, 0.07f, 46f, 0.35f),
                ControlElement("back", ControlKind.BUTTON, NativeBridge.BACK, "Back", 0.42f, 0.07f, 46f, 0.35f),

                // Push-to-talk, between Back and Start. Hidden unless voice
                // chat is on: GameActivity decides that at every start.
                ControlElement("talk", ControlKind.BUTTON, NativeBridge.TALK, "Talk", 0.50f, 0.07f, 46f, 0.35f, visible = false),
            )
        )
    }
}
