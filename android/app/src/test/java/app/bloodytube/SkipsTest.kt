package app.bloodytube

import app.bloodytube.data.Deed
import app.bloodytube.data.Part
import app.bloodytube.data.PartKind
import app.bloodytube.data.Segments
import app.bloodytube.play.turnAt
import org.junit.Assert.*
import org.junit.Test

class SkipsTest {
    private val ad = Part(PartKind.Sponsor, 10_000, 20_000, "ad")
    private val intro = Part(PartKind.Intro, 15_000, 25_000, "intro")
    private val joke = Part(PartKind.Filler, 40_000, 50_000, "joke")

    private fun turn(at: Long, parts: List<Part> = listOf(ad), spared: Set<String> = emptySet(), playing: Boolean = true, length: Long = 100_000, deed: (Part) -> Deed = { Deed.Once }) = turnAt(at, length, parts, spared, playing, deed)

    @Test fun `waits for the next edge`() {
        assertEquals(10_000L, turn(0).next)
        assertNull(turn(0).jump)
        assertNull(turn(20_000).jump)
        assertNull(turn(20_000).next)
    }

    @Test fun `skips from the first moment of a part`() { assertEquals(ad, turn(10_000).jump) }
    @Test fun `leaves a paused video alone`() { assertNull(turn(12_000, playing = false).jump) }

    @Test fun `plays a part that was skipped before, and offers a button`() {
        val t = turn(12_000, spared = setOf("ad"))
        assertNull(t.jump)
        assertEquals(ad, t.ask)
    }

    @Test fun `offers a button instead of skipping`() {
        val t = turn(12_000) { Deed.Ask }
        assertNull(t.jump)
        assertEquals(ad, t.ask)
        assertEquals(20_000L, t.next)
    }

    @Test fun `only shows a part on the bar`() {
        val t = turn(45_000, listOf(joke)) { Deed.Mark }
        assertNull(t.jump)
        assertNull(t.ask)
    }

    @Test fun `jumps to the far end where parts overlap`() { assertEquals(intro, turn(16_000, listOf(ad, intro)).jump) }

    @Test fun `never skips a whole video by itself`() {
        val t = turn(0, listOf(ad.copy(from = 0, to = 100_000)))
        assertNull(t.jump)
        assertNotNull(t.ask)
    }

    @Test fun `does not skip again once the end is reached`() { assertNull(turn(99_999, listOf(ad.copy(from = 90_000, to = 105_000))) { Deed.Always }.jump) }

    @Test fun `reads only the parts of the asked video`() {
        val text = """[{"videoID":"other","segments":[{"category":"sponsor","actionType":"skip","segment":[1,2],"UUID":"x"}]},
            {"videoID":"mine","segments":[
                {"category":"outro","actionType":"skip","segment":[30.5,40],"UUID":"b"},
                {"category":"sponsor","actionType":"skip","segment":[1.25,2.5],"UUID":"a"},
                {"category":"sponsor","actionType":"mute","segment":[3,4],"UUID":"c"},
                {"category":"something new","actionType":"skip","segment":[5,6],"UUID":"d"},
                {"category":"intro","actionType":"skip","segment":[7,7],"UUID":"e"}]}]"""
        assertEquals(listOf(Part(PartKind.Sponsor, 1250, 2500, "a"), Part(PartKind.Outro, 30_500, 40_000, "b")), Segments.parts(text, "mine"))
        assertTrue(Segments.parts(text, "nobody").isEmpty())
    }
}
