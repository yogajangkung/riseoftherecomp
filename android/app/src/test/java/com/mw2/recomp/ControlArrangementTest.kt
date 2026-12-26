package com.mw2.recomp

import kotlin.math.hypot
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/** ControlLayout.arranged on the screens devices have: on the glass, clear of the cutout and of each other, thumb-sized. */
class ControlArrangementTest {
    private val screens = mapOf(
        "small 16:9" to ControlScreen(568f, 320f),
        "16:9" to ControlScreen(640f, 360f),
        "18:9" to ControlScreen(720f, 360f),
        "20:9 with a cutout" to ControlScreen(800f, 360f, left = 36f),
        "S25 Ultra at 720p" to ControlScreen(832f, 384f, left = 40f),
        "S25 Ultra turned round" to ControlScreen(832f, 384f, right = 40f),
        "21:9" to ControlScreen(960f, 411f),
        "fold open" to ControlScreen(841f, 701f),
        "4:3 tablet" to ControlScreen(1024f, 768f),
        "16:10 tablet" to ControlScreen(1280f, 800f),
    )

    @Test
    fun everythingIsOnTheGlassAndApart() {
        for ((name, screen) in screens) {
            val shown = ControlLayout.arranged(screen).elements.filter { it.visible && it.kind != ControlKind.LOOK }
            assertEquals(15, shown.size)
            for (c in shown) {
                val x = c.xFrac * screen.width
                val y = c.yFrac * screen.height
                val r = c.sizeDp / 2f
                assertTrue(
                    "${c.id} runs off: $name",
                    x - r >= screen.left && x + r <= screen.width - screen.right && y - r >= 0f && y + r <= screen.height,
                )
                assertTrue("${c.id} is too small to press on $name: ${c.sizeDp}", c.sizeDp >= 34f)
            }
            for (a in shown) for (b in shown) if (a.id < b.id) {
                val apart = hypot((a.xFrac - b.xFrac) * screen.width, (a.yFrac - b.yFrac) * screen.height)
                assertTrue("${a.id} lies over ${b.id}: $name", apart >= (a.sizeDp + b.sizeDp) / 2f)
            }
        }
    }

    @Test
    fun bothSticksAreThereOnTheirOwnSides() {
        for (screen in screens.values) {
            val layout = ControlLayout.arranged(screen)
            assertTrue(layout.find("stick")!!.let { it.visible && it.xFrac < 0.5f })
            assertTrue(layout.find("right_stick")!!.let { it.visible && it.xFrac > 0.5f })
        }
    }

    @Test
    fun anotherScreenMovesTheArrangementAndNotThePlayersOwn() {
        val phone = screens.getValue("16:9")
        val tablet = screens.getValue("4:3 tablet")
        val layout = ControlLayout.arranged(phone)
        layout.find("a")!!.alpha = 0.9f
        layout.fit(tablet)
        assertEquals(ControlLayout.arranged(tablet).find("a")!!.xFrac, layout.find("a")!!.xFrac, 0f)
        assertEquals(0.9f, layout.find("a")!!.alpha, 0f)
        layout.find("a")!!.xFrac = 0.6f
        layout.fit(phone)
        assertEquals(0.6f, layout.find("a")!!.xFrac, 0f)
        layout.resetAll()
        assertEquals(ControlLayout.arranged(phone).find("a")!!.xFrac, layout.find("a")!!.xFrac, 0f)
    }
}
