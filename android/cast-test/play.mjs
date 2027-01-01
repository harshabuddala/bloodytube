import assert from 'node:assert/strict'
import {once} from 'node:events'
import {createServer} from 'node:http'
import {fileURLToPath} from 'node:url'
import {chromium} from 'playwright-core'

const [, , manifest, mode] = process.argv
const video = mode === 'video'
const shakaScript = fileURLToPath(new URL('./node_modules/shaka-player/dist/shaka-player.compiled.js', import.meta.url))
const browser = await chromium.launch(process.env.CHROME_BIN
    ? {executablePath: process.env.CHROME_BIN}
    : {channel: 'chrome'})

// Use a second loopback port to exercise the relay's cross-origin headers in Chrome.
const server = createServer((_, response) => {
    response.writeHead(200, {'Content-Type': 'text/html'})
    response.end('<video muted playsinline></video>')
})

try {
    server.listen(0, '127.0.0.1')
    await once(server, 'listening')
    const page = await browser.newPage()
    const errors = []
    page.setDefaultTimeout(12_000)
    page.on('console', message => {
        if (message.type() === 'error') console.error(message.text())
    })
    const partial = new Set()
    page.on('pageerror', error => errors.push(error.message))
    page.on('response', response => {
        if (response.status() === 206 && response.headers()['content-range']?.startsWith('bytes ')) {
            partial.add(new URL(response.url()).pathname.split('/').pop())
        }
    })

    await page.goto(`http://127.0.0.1:${server.address().port}/`)
    await page.addScriptTag({path: shakaScript})
    await page.evaluate(async url => {
        shaka.polyfill.installAll()
        const media = document.querySelector('video')
        const player = new shaka.Player()
        // Keep the seek target outside the initial buffer.
        player.configure({streaming: {bufferingGoal: 3, rebufferingGoal: 1}})
        window.player = player
        player.addEventListener('error', event => { throw Error('Shaka error ' + event.detail.code) })
        await player.attach(media)
        try {
            await player.load(url)
        } catch (error) {
            throw Error(error.message)
        }
        await media.play()
    }, manifest)

    await page.waitForFunction(() => document.querySelector('video').currentTime > 0.5)
    const expected = new Set(video ? ['picture', 'heard'] : ['sound'])
    assert.deepEqual(partial, expected, 'Expected partial responses during initial playback')
    partial.clear()
    await page.evaluate(() => {
        const media = document.querySelector('video')
        media.pause()
        media.currentTime = 17
    })
    await page.waitForFunction(() => {
        const media = document.querySelector('video')
        return media.paused && !media.seeking && Math.abs(media.currentTime - 17) < 0.1
    })
    await page.evaluate(() => document.querySelector('video').play())
    await page.waitForFunction(() => document.querySelector('video').currentTime > 17.5)
    const decoded = await page.evaluate(() => {
        const media = document.querySelector('video')
        return {frames: media.webkitDecodedFrameCount, audioBytes: media.webkitAudioDecodedByteCount}
    })
    assert.ok(decoded.audioBytes > 0, 'No decoded audio')
    assert.equal(decoded.frames > 0, video, 'Unexpected video frame count')
    assert.deepEqual(partial, expected, 'Expected new partial responses after seeking')
    await page.evaluate(() => window.player.destroy())
    assert.deepEqual(errors, [])
    console.log(mode, decoded, 'HTTP 206', ...partial)
} finally {
    server.close()
    await browser.close()
}
