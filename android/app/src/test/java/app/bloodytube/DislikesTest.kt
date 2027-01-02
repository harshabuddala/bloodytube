package app.bloodytube

import app.bloodytube.data.Disliked
import app.bloodytube.data.Dislikes
import app.bloodytube.data.shortCount
import kotlinx.coroutines.runBlocking
import org.junit.Assert.*
import org.junit.Test
import java.security.MessageDigest
import java.util.Base64

class DislikesTest {
    @Test fun `writes counts like YouTube does`() {
        assertEquals(listOf("0", "999", "1K", "1.2K", "9.9K", "12K", "524K", "1M", "2.3M", "1.5B"), listOf(0L, 999, 1000, 1250, 9999, 12_900, 524_795, 1_000_000, 2_345_678, 1_500_000_000).map(::shortCount))
    }

    @Test fun `counts the own dislike once`() {
        assertEquals(11L, Disliked(10, mine = false).shown(true))
        assertEquals(10L, Disliked(10, mine = true).shown(true))
        assertEquals(9L, Disliked(10, mine = true).shown(false))
        assertEquals(0L, Disliked(0, mine = true).shown(false))
    }

    @Test fun `knows no count for a deleted video`() {
        assertEquals(524_795L, Dislikes.count("""{"dislikes":524795,"deleted":false}"""))
        assertNull(Dislikes.count("""{"dislikes":5,"deleted":true}"""))
        assertNull(Dislikes.count("{}"))
    }

    @Test fun `counts the zero bits in front`() {
        assertEquals(0, Dislikes.zeroBits(byteArrayOf(-1)))
        assertEquals(7, Dislikes.zeroBits(byteArrayOf(1)))
        assertEquals(11, Dislikes.zeroBits(byteArrayOf(0, 0x1F)))
        assertEquals(16, Dislikes.zeroBits(byteArrayOf(0, 0)))
    }

    @Test fun `solves a puzzle`() = runBlocking {
        val challenge = ByteArray(16) { it.toByte() }
        val solution = Base64.getDecoder().decode(Dislikes.solve(Base64.getEncoder().encodeToString(challenge), 10)!!)
        assertEquals(4, solution.size)
        assertTrue(Dislikes.zeroBits(MessageDigest.getInstance("SHA-512").digest(solution + challenge)) >= 10)
    }

    @Test fun `refuses a puzzle it does not understand`() = runBlocking {
        assertNull(Dislikes.solve(Base64.getEncoder().encodeToString(ByteArray(8)), 10))
        assertNull(Dislikes.solve(Base64.getEncoder().encodeToString(ByteArray(16)), 60))
    }
}
