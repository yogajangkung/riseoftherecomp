package com.mw2.recomp

import org.junit.Assert.assertEquals
import org.junit.Assume.assumeTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

/**
 * Rise of the Tomb Raider's jump tables as the phone adds them (InTextTables.kt) and as
 * tools/intext_switch_tables.py does: the same file to the byte. Needs the disc's executable and the
 * tables made from it (tools/recomp_rottr.sh tables), which no checkout has: skipped without them.
 */
class InTextTablesRottrTest {
    @get:Rule
    val folder = TemporaryFolder()

    @Test
    fun theScriptsTables() {
        val root = generateSequence(File("").absoluteFile) { it.parentFile }.first { File(it, "config/ROTTR.toml").isFile }
        val executable = File(root, "rottr/tu0/default.xex")
        val whole = File(root, "config/rottr_switch_tables.toml")
        assumeTrue(Title.isRottr && executable.isFile && whole.isFile)
        val wanted = whole.readText(Charsets.ISO_8859_1)
        val tables = folder.newFile()
        // What XenonAnalyse wrote, before the script's first entry.
        tables.writeText(wanted.substringBefore("\n# ---- IN-TEXT JUMPTABLE"), Charsets.ISO_8859_1)
        val added = InTextTables.add(executable, tables)
        assertEquals(wanted.split("# ---- IN-TEXT JUMPTABLE").size - 1, added)
        assertEquals(wanted, tables.readText(Charsets.ISO_8859_1))
    }
}
