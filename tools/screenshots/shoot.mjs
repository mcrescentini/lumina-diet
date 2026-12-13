// Regenerates the README screenshots (docs/screenshots/{it,en}-*.jpg) from the built UI
// with sample data (mock.js) in headless Chrome. Usage, from the repository root:
//   (cd app/frontend && npm run build) && (cd tools/screenshots && npm install && npm run shoot)
// CHROME=/path/to/chrome overrides the browser.
import { createServer } from 'node:http'
import { readFile, mkdir } from 'node:fs/promises'
import { extname, join, resolve } from 'node:path'
import puppeteer from 'puppeteer-core'

const root = resolve(import.meta.dirname, '../..')
const dist = join(root, 'app/frontend/dist')
const out = join(root, 'docs/screenshots')
const types = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.png': 'image/png', '.svg': 'image/svg+xml' }

const server = createServer(async (req, res) => {
  const path = new URL(req.url, 'http://x').pathname
  try {
    if (path === '/__mock.js') {
      res.writeHead(200, { 'content-type': types['.js'] })
      return res.end(await readFile(join(import.meta.dirname, 'mock.js')))
    }
    const file = join(dist, path === '/' ? 'index.html' : path)
    let body = await readFile(file)
    if (path === '/') body = body.toString().replace('<head>', '<head>\n    <script src="/__mock.js"></script>')
    res.writeHead(200, { 'content-type': types[extname(file)] || 'application/octet-stream' })
    res.end(body)
  } catch {
    res.writeHead(404).end()
  }
}).listen(0)
const base = `http://127.0.0.1:${server.address().port}/`

const browser = await puppeteer.launch({
  executablePath: process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  args: ['--hide-scrollbars', '--font-render-hinting=none'],
})
await mkdir(out, { recursive: true })
const wait = (ms) => new Promise((r) => setTimeout(r, ms))

// Each shot: name, theme, and what to do once the app is loaded.
const tab = (i) => (p) => p.$$eval('nav .tab', (b, i) => b[i].click(), i)
const shots = [
  ['optimize', 'dark', async () => {}],
  ['result', 'dark', (p) => p.evaluate(() => window.__demoDrop())],
  ['automations', 'dark', tab(1)],
  ['stats', 'dark', tab(2)],
  ['settings', 'dark', tab(3)],
  ['about', 'dark', (p) => p.click('header .info')],
  ['light', 'light', (p) => p.evaluate(() => window.__demoDrop())],
]

for (const lang of ['it', 'en']) {
  for (const [name, theme, act] of shots) {
    const page = await browser.newPage()
    // Not a Mac user agent: the Mac layout leaves room for traffic lights that a browser has not got.
    await page.setUserAgent('Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140 Safari/537.36')
    await page.emulateMediaFeatures([{ name: 'prefers-reduced-motion', value: 'reduce' }])
    await page.setViewport({ width: 920, height: 640, deviceScaleFactor: 2 })
    await page.evaluateOnNewDocument((l) => Object.defineProperty(navigator, 'language', { get: () => l }), lang)
    await page.goto(`${base}?lang=${lang}&theme=${theme}`, { waitUntil: 'networkidle0' })
    await page.waitForSelector('nav .tab')
    await act(page)
    await wait(400)
    const file = join(out, `${lang}-${name}.jpg`)
    await page.screenshot({ path: file, type: 'jpeg', quality: 86 })
    console.log(file)
    await page.close()
  }
}
await browser.close()
server.close()
