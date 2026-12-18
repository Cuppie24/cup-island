const symbol = (k) => '<span class="symbol" aria-hidden="true" data-glyph="' + glyphs[k] + '">' + fluent[k] + '</span>'
if (navigator.userAgent.includes('Windows')) document.documentElement.classList.add('nativeicons')
let opened = true,
  track = 0,
  repeat = false,
  shuffle = false,
  dragging = false,
  swing = 0,
  last = 0
// HoliznaCC0 via SoundSafari/CC0-1.0-Music, freemusicarchive.org/HoliznaCC0 - House Of The Rising Sun.mp3
// Original illustrated artwork made for this preview.
const tracks = ['House of the Rising Sun', 'The Entertainer'],
  artists = ['HoliznaCC0', 'Scott Joplin'],
  sources = ['sun.mp3', 'rag.mp3'],
  media = new Audio(),
  pal = [
    {
      islandColor: [0, 0, 0],
      titleTextColor: [255, 255, 255],
      bodyTextColor: [255, 255, 255, 0.7],
      captionTextColor: [255, 255, 255, 0.55],
      trackColor: [255, 255, 255, 0.24],
      liveColor: [255, 255, 255, 0.9],
      tabSelectedColor: [255, 255, 255, 0.16],
    },
    {
      islandColor: [24, 9, 42],
      titleTextColor: [238, 218, 255],
      bodyTextColor: [238, 218, 255, 0.75],
      captionTextColor: [238, 218, 255, 0.6],
      trackColor: [191, 90, 242, 0.28],
      liveColor: [191, 90, 242],
      tabSelectedColor: [191, 90, 242, 0.24],
    },
    {
      islandColor: [3, 26, 33],
      titleTextColor: [206, 255, 247],
      bodyTextColor: [206, 255, 247, 0.75],
      captionTextColor: [206, 255, 247, 0.6],
      trackColor: [0, 224, 199, 0.28],
      liveColor: [0, 224, 199],
      tabSelectedColor: [0, 224, 199, 0.24],
    },
    {
      islandColor: [38, 10, 5],
      titleTextColor: [255, 224, 206],
      bodyTextColor: [255, 224, 206, 0.75],
      captionTextColor: [255, 224, 206, 0.6],
      trackColor: [255, 112, 51, 0.28],
      liveColor: [255, 112, 51],
      tabSelectedColor: [255, 112, 51, 0.24],
    },
    {
      islandColor: [11, 27, 6],
      titleTextColor: [234, 255, 206],
      bodyTextColor: [234, 255, 206, 0.75],
      captionTextColor: [234, 255, 206, 0.6],
      trackColor: [170, 255, 0, 0.28],
      liveColor: [170, 255, 0],
      tabSelectedColor: [170, 255, 0, 0.24],
    },
    {
      islandColor: [40, 5, 28],
      titleTextColor: [255, 216, 236],
      bodyTextColor: [255, 216, 236, 0.75],
      captionTextColor: [255, 216, 236, 0.6],
      trackColor: [255, 64, 163, 0.28],
      liveColor: [255, 64, 163],
      tabSelectedColor: [255, 64, 163, 0.24],
    },
    {
      islandColor: [5, 12, 42],
      titleTextColor: [214, 229, 255],
      bodyTextColor: [214, 229, 255, 0.75],
      captionTextColor: [214, 229, 255, 0.6],
      trackColor: [64, 142, 255, 0.28],
      liveColor: [64, 142, 255],
      tabSelectedColor: [64, 142, 255, 0.24],
    },
    {
      islandColor: [246, 246, 248],
      titleTextColor: [20, 20, 28],
      bodyTextColor: [20, 20, 28, 0.72],
      captionTextColor: [20, 20, 28, 0.58],
      trackColor: [20, 20, 28, 0.14],
      liveColor: [0, 122, 255],
      tabSelectedColor: [0, 122, 255, 0.18],
    },
    {
      islandColor: [255, 236, 229],
      titleTextColor: [74, 22, 34],
      bodyTextColor: [74, 22, 34, 0.72],
      captionTextColor: [74, 22, 34, 0.58],
      trackColor: [74, 22, 34, 0.14],
      liveColor: [255, 77, 109],
      tabSelectedColor: [255, 77, 109, 0.18],
    },
    {
      islandColor: [231, 248, 240],
      titleTextColor: [8, 52, 38],
      bodyTextColor: [8, 52, 38, 0.72],
      captionTextColor: [8, 52, 38, 0.58],
      trackColor: [8, 52, 38, 0.14],
      liveColor: [0, 168, 120],
      tabSelectedColor: [0, 168, 120, 0.18],
    },
    {
      islandColor: [241, 237, 255],
      titleTextColor: [40, 24, 84],
      bodyTextColor: [40, 24, 84, 0.72],
      captionTextColor: [40, 24, 84, 0.58],
      trackColor: [40, 24, 84, 0.14],
      liveColor: [124, 77, 255],
      tabSelectedColor: [124, 77, 255, 0.18],
    },
    {
      islandColor: [246, 239, 226],
      titleTextColor: [62, 42, 20],
      bodyTextColor: [62, 42, 20, 0.72],
      captionTextColor: [62, 42, 20, 0.58],
      trackColor: [62, 42, 20, 0.14],
      liveColor: [204, 122, 24],
      tabSelectedColor: [204, 122, 24, 0.18],
    },
    {
      islandColor: [233, 244, 255],
      titleTextColor: [10, 38, 74],
      bodyTextColor: [10, 38, 74, 0.72],
      captionTextColor: [10, 38, 74, 0.58],
      trackColor: [10, 38, 74, 0.14],
      liveColor: [0, 132, 230],
      tabSelectedColor: [0, 132, 230, 0.18],
    },
  ]
media.preload = 'metadata'
media.volume = 0.45
media.onloadedmetadata = () => {
  media.currentTime = 48
  media.onloadedmetadata = null
}
media.src = sources[0]
const duration = () => (Number.isFinite(media.duration) ? media.duration : [306.46, 156.89][track])
const wallpaper = new Image()
wallpaper.onload = () => all('.glassy').forEach(refract)
wallpaper.src = 'mountains.webp'
function island(i) {
  const main = page === 1 || page === 2
  const controls = ['speaker', 'shuffle', 'prev', 'play', 'next', 'repeat', 'lyrics']
    .map(
      (k, j) =>
        '<span ' +
        (main && j != 6 ? 'role="button" tabindex="-1" ' : '') +
        'title="' +
        ['Mute', 'Shuffle', 'Previous', 'Play or pause', 'Next', 'Repeat', 'No lyrics'][j] +
        '" data-play="' +
        k +
        '" class="' +
        ['', '', 'skip', 'primaryPlay', 'skip', '', 'disabled'][j] +
        '" style="left:' +
        [18, 62, 151, 215, 289, 382, 426][j] +
        'px">' +
        symbol(k) +
        '</span>',
    )
    .join('')
  return (
    '<span class=isle data-id="' +
    i +
    '" ' +
    (main ? 'role=button tabindex=0 aria-label="Toggle music card"' : '') +
    '><span class=skin><canvas></canvas><b></b><span class=shell></span><span class=bloom></span><svg class=outline aria-hidden=true><defs><linearGradient id=shine5 x1="0" y1="0" x2="1" y2=".45"><stop stop-color="white" stop-opacity=".75"/><stop offset=".26" stop-color="white" stop-opacity=".03"/><stop offset=".48" stop-color="white" stop-opacity=".02"/><stop offset=".83" stop-color="white" stop-opacity=".58"/><stop offset="1" stop-color="white" stop-opacity=".22"/></linearGradient><linearGradient id=bottom5 x1="0" y1="0" x2="0" y2="1"><stop offset=".4" stop-color="var(--glowEdge)" stop-opacity="0"/><stop offset="1" stop-color="var(--glowEdge)"/></linearGradient></defs><path class="shine"/><path class="seam"/><path class="accent"/></svg></span><span class=mini><span class=cover></span><span class=track></span><span class=waves><i></i><i></i><i></i></span></span><span class=full><span class=tools>' +
    symbol('search') +
    '<span class=previewTheme role=button tabindex="-1" aria-label="Dark mode"><svg viewBox="0 0 24 24" aria-hidden="true"><path class="themeDisc" d="M12 3 C10.6 8.5 15.5 13.4 21 12 C21 16.97 16.97 21 12 21 C7.03 21 3 16.97 3 12 C3 7.03 7.03 3 12 3 Z"/><path class="themeRays" d="M12 1.6v2.2 M12 20.2v2.2 M1.6 12h2.2 M20.2 12h2.2 M4.65 4.65l1.55 1.55 M17.8 17.8l1.55 1.55 M4.65 19.35l1.55-1.55 M17.8 6.2l1.55-1.55"/></svg></span><span class=middle>' +
    symbol('music') +
    symbol('timer') +
    symbol('tasks') +
    '</span>' +
    symbol('eye') +
    symbol('gear') +
    '</span><span class=bodycard><span class=cover></span><span class=meta><b></b><span class=artist></span><span class=source></span></span><span class=times><span></span><span></span></span><span class=scrub ' +
    (main ? 'role=slider aria-label="Seek" tabindex="-1" aria-valuemin=0 aria-valuemax=64' : '') +
    '><svg viewBox="0 0 367 24"><line y1="12" y2="12" x2="367"/><path/><rect rx="2" y="4" width="4" height="16"/></svg></span><span class=transport>' +
    controls +
    '</span></span></span></span>'
  )
}

// Both top arcs touch on the line between their centres. They share a tangent even on a reversal.
function outline(w, h, attached, small) {
  const r = Math.min(w / 2, h / 2, small ? 15 : 34),
    e = (small ? 6 : 8) * attached
  const x = 8 + r,
    dy = r * (1 - attached),
    cy = e + dy,
    d = Math.sqrt(Math.max(0, (r + e) ** 2 - dy ** 2))
  const start = x - d,
    touch = start + (d * e) / (r + e),
    ty = e + (dy * e) / (r + e),
    end = w + 16
  return (
    'M' +
    start +
    ' 0 A' +
    e +
    ' ' +
    e +
    ' 0 0 1 ' +
    touch +
    ' ' +
    ty +
    ' A' +
    r +
    ' ' +
    r +
    ' 0 0 0 8 ' +
    cy +
    ' V' +
    (h - r) +
    ' a' +
    r +
    ' ' +
    r +
    ' 0 0 0 ' +
    r +
    ' ' +
    r +
    ' H' +
    (end - x) +
    ' a' +
    r +
    ' ' +
    r +
    ' 0 0 0 ' +
    r +
    ' ' +
    -r +
    ' V' +
    cy +
    ' A' +
    r +
    ' ' +
    r +
    ' 0 0 0 ' +
    (end - touch) +
    ' ' +
    ty +
    ' A' +
    e +
    ' ' +
    e +
    ' 0 0 1 ' +
    (end - start) +
    ' 0'
  )
}
function geometry(el, state, small) {
  el.frame5 = state
  const [w, h, y, a] = state,
    shape = outline(w, h, a, small)
  el.style.width = w + 'px'
  el.style.height = h + 'px'
  el.style.top = y + 'px'
  const skin = el.querySelector('.skin')
  skin.style.clipPath = 'path("' + shape + 'Z")'
  if (small) return
  if (el.classList.contains('liquid')) refract(el)
  const rim = skin.querySelector('.shine')
  rim.setAttribute('d', shape)
  skin.querySelector('.accent').setAttribute('d', shape)
  const startX = parseFloat(shape.slice(1))
  skin.querySelector('.seam').setAttribute('d', 'M' + startX + ' 0 H' + (w + 16 - startX) + ' v.001')
  skin.querySelector('.seam').style.opacity = (1 - a) ** 3
  el.style.setProperty('--crop', Math.max(0, (480 - w) / 2) + 'px')
  el.style.setProperty('--cut', Math.max(0, 280 - h) + 'px')
}
function reshape(el, open, small = false) {
  const parent = el.parentNode,
    style = +(small ? parent.parentNode.dataset.style : el.dataset.id)
  const floating = style === 1 || (style === 2 && open)
  const target = [
    small ? parent.clientWidth * (open ? 0.76 : 0.48) : open ? 480 : 260,
    small ? (open ? parent.clientHeight * 0.65 : 19) : open ? 280 : 32,
    floating ? s.gap : 0,
    +!floating,
  ]
  const key = target.join()
  if (el.target5 === key) return
  el.target5 = key
  cancelAnimationFrame(el.anim5)
  const start = el.frame5,
    instant = !start || reduce.matches || Math.abs(target[0] - start[0]) < 0.01
  if (instant) {
    geometry(el, target, small)
    return
  }
  const frames = native.motion[style === 2 ? s.gap : 0][+open],
    ms = small ? 255 : frames[0],
    begin = performance.now()
  el.style.setProperty('--reveal', frames[1] + 'ms')
  const step = (now) => {
    if (!el.isConnected) return
    const t = Math.max(0, Math.min(1, (now - begin) / ms))
    if (t === 1) {
      geometry(el, target, small)
      return
    }
    const i = Math.floor(t * 24),
      part = t * 24 - i
    const at = (j) => (small ? 1 - (1 - t) ** 3 : frames[i + 2][j] * (1 - part) + frames[i + 3][j] * part)
    const px = at(0),
      py = at(1),
      blend = Math.max(0, Math.min(1, py))
    const progress = [px, py, blend, blend]
    geometry(
      el,
      start.map((v, k) => v + (target[k] - v) * progress[k]),
      small,
    )
    el.anim5 = requestAnimationFrame(step)
  }
  el.anim5 = requestAnimationFrame(step)
}
function setupChoices() {
  for (const btn of all('.choice')) {
    const el = btn.querySelector('.miniature')
    const sync = () => reshape(el, btn.matches(':hover,:focus-visible,.adjusting'), true)
    btn.onpointerenter = btn.onpointerleave = btn.onfocus = btn.onblur = sync
    sync()
  }
}
function gradient(color, height, curve) {
  const stops = []
  for (let i = 0; i < 9; i++) {
    let a = Math.round(255 * color[3] * Math.pow(1 - i / 8, curve)) / 255
    stops.push('rgba(' + color.slice(0, 3) + ',' + a + ') ' + (height * i) / 8 + 'px')
  }
  return 'linear-gradient(to top,' + stops.join(',') + ')'
}

function pigment(el, open) {
  const idx = s.theme,
    name = Object.keys(colors)[idx],
    music = (track ? native.themes : risingColors)[name]
  const glass = music.light ? 0 : !open && s.glass === 2 ? 1 : s.glass
  const cover = page === 2 && s.cover && (open || s.compact) && !media.paused
  const t = cover ? music : pal[idx],
    base = t.islandColor.slice(0, 3)
  const morph = el.wasOpen !== undefined && el.wasOpen !== open
  const pillChanged = el.lastCompact !== s.compact
  if (pillChanged && el.wasOpen !== undefined) {
    for (const a of el.getAnimations({ subtree: true })) {
      if (!(a instanceof CSSTransition)) continue
      const remaining = a.effect.getComputedTiming().endTime - (a.currentTime ?? 0)
      if (remaining > 160 && a.effect.getTiming().duration >= 800) a.updatePlaybackRate(remaining / 160)
    }
  }
  el.lastCompact = s.compact
  const fade =
    el.wasOpen === undefined ? 0 : pillChanged ? 160 : morph ? 300 : el.lastTheme !== idx ? 180 : [4000, 2000, 800][s.fade]
  const set = (k, v) => el.style.setProperty('--' + k, v)
  set('fadeTime', fade + 'ms')
  el.wasOpen = open
  el.lastTheme = idx
  set('base', 'rgb(' + base + ')')
  set('fill', 'rgb(' + base + ')')
  set('tint', 'rgba(' + base + ',' + [0.3, 0.1, 0.04][s.opacity] + ')')
  set('light', [0.74, 1, 1.3][s.opacity])
  for (const [k, key] of Object.entries({
    fg: 'titleTextColor',
    body: 'bodyTextColor',
    caption: 'captionTextColor',
    selected: 'tabSelectedColor',
    rail: 'trackColor',
    live: 'liveColor',
  }))
    set(k, 'rgba(' + t[key] + ')')
  const glow = cover && !music.light
  el.classList.toggle('glassy', !!glass)
  el.classList.toggle('liquid', glass === 2)
  el.classList.toggle('lit', glow)
  el.classList.toggle('paleCover', cover && !!music.light)
  if (!music.light) {
    set('glowCard', gradient(music.islandCardGlowColor, 48, 1.6))
    set('glowPill', gradient(music.islandGlowColor, 40, 2.5))
    set('glowEdge', 'rgba(' + music.islandGlowEdgeColor + ')')
    set('halo', 'rgba(' + music.artGlowColor + ')')
  }
  if (cover && music.light) set('rightFill', 'rgba(' + music.islandSecondColor + ')')
  return glass
}

function paint(el, open) {
  const hero = el.closest('.hero'),
    i = +el.dataset.id,
    flt = i == 1 || (i == 2 && open)
  const box = el.parentNode
  el.style.zoom = Math.min(1, (box.clientWidth - 14) / 480, (box.clientHeight - 12) / 300)
  el.style.setProperty('--gap', s.gap + 'px')
  el.classList.toggle('open', open)
  el.classList.toggle('float', flt)
  el.classList.toggle('bottom', !!s.tabs)
  if (hero) {
    el.setAttribute('aria-expanded', open)
    el.querySelectorAll('[tabindex="-1"],[tabindex="0"]').forEach((x) => (x.tabIndex = open ? 0 : -1))
  }
  const glass = pigment(el, open)
  reshape(el, open)
  el.classList.toggle('rest', media.paused)
  el.classList.toggle('second', !!track)
  el.classList.toggle('plainbar', !s.wave)
  el.querySelector('.track').textContent = tracks[track] + ' – ' + artists[track]
  el.querySelector('.meta b').textContent = tracks[track]
  el.querySelector('.artist').textContent = artists[track]
  el.querySelector('.source').textContent = track ? 'Frog Legs · Ragtime Era Favorites' : 'Free Music Archive'
  el.querySelector('[data-play=play]').innerHTML = symbol(media.paused ? 'play' : 'pause')
  el.querySelector('[data-play=speaker]').innerHTML = symbol(media.muted ? 'mute' : 'speaker')
  el.querySelector('[data-play=speaker]').classList.toggle('enabled', media.muted)
  el.querySelector('[data-play=repeat]').classList.toggle('enabled', repeat)
  el.querySelector('[data-play=shuffle]').classList.toggle('enabled', shuffle)
  if (glass) requestAnimationFrame(() => refract(el))
  if (hero) {
    el.onclick = (e) => {
      e.stopPropagation()
      if (e.target.closest('.scrub')) return
      if (open && e.target.closest('.previewTheme')) return toggleTheme()
      let cmd = e.target.closest('[data-play]')?.dataset.play
      if (open && cmd == 'lyrics') return
      if (!open || !cmd) {
        opened = !open
        paint(el, opened)
        return
      }
      if (cmd == 'play') media.paused ? startMusic() : media.pause()
      if (cmd == 'speaker') media.muted = !media.muted
      if (cmd == 'repeat') media.loop = repeat = !repeat
      if (cmd == 'shuffle') shuffle = !shuffle
      if (cmd == 'next' || cmd == 'prev') skip()
      cards()
    }
    hero.onclick = () => {
      opened = false
      cards()
    }
    el.onkeydown = (e) => {
      if (e.target.closest('.previewTheme') && (e.key == 'Enter' || e.key == ' ')) {
        e.preventDefault()
        toggleTheme()
        return
      }
      if (e.key == 'Enter' || e.key == ' ') {
        e.preventDefault()
        e.target.click()
      }
      if (e.key == 'Escape') {
        opened = false
        cards()
      }
    }
    const bar = el.querySelector('.scrub')
    function seek(e) {
      const r = bar.getBoundingClientRect()
      media.currentTime = Math.min(duration(), Math.max(0, ((e.clientX - r.x) / r.width) * duration()))
    }
    bar.onpointerdown = (e) => {
      dragging = true
      bar.setPointerCapture(e.pointerId)
      seek(e)
    }
    bar.onpointermove = (e) => {
      if (dragging) seek(e)
    }
    bar.onlostpointercapture = () => (dragging = false)
    bar.onkeydown = (e) => {
      if (['ArrowRight', 'ArrowLeft'].includes(e.key)) {
        e.preventDefault()
        media.currentTime = Math.max(0, Math.min(duration(), media.currentTime + (e.key == 'ArrowRight' ? 2 : -2)))
      }
    }
  }
  draw(el)
  if (open && !media.paused) playFrame()
}
function startMusic() {
  media.play().catch(() => notify('Playback unavailable in this browser'))
}
function skip() {
  track = 1 - track
  media.src = sources[track]
  startMusic()
}
media.onended = () => {
  if (shuffle && Math.random() < 0.5) {
    media.currentTime = 0
    startMusic()
  } else skip()
}
let ticking = false
function playFrame() {
  if (!ticking && !document.hidden && Q('.isle.open')) {
    ticking = true
    last = performance.now()
    requestAnimationFrame(tick)
  }
}
media.onplay = media.onpause = () => {
  cards()
  playFrame()
}
document.addEventListener('visibilitychange', () => {
  if (document.hidden) media.pause()
  else cards()
})
function draw(el) {
  const time = media.currentTime || 0,
    head = (time / duration()) * 367,
    bar = el.querySelector('.scrub')
  const clock = (n) => Math.floor(n / 60) + ':' + String(Math.floor(n % 60)).padStart(2, '0')
  el.querySelector('.times span').textContent = clock(time)
  el.querySelector('.times span:last-child').textContent = '-' + clock(duration() - time)
  bar.setAttribute('aria-valuemax', Math.floor(duration()))
  bar.setAttribute('aria-valuenow', Math.floor(time))
  bar.querySelector('line').setAttribute('x1', head)
  let d = 'M' + head + ' 12'
  if (swing > 0.001) {
    for (let x = 0.65; x < head + 0.65; x += 0.65) {
      let b = Math.min(head, x),
        f = Math.min(1, b / 26)
      d +=
        'L' +
        (head - b).toFixed(2) +
        ' ' +
        (12 - 3 * swing * f * f * (3 - 2 * f) * Math.sin(6.283185 * (-b / 28 - time / 1.5 - head / 56))).toFixed(2)
    }
  } else d += 'L0 12'
  bar.querySelector('path').setAttribute('d', d)
  bar.querySelector('rect').setAttribute('x', head - 2)
}
function tick(now) {
  const old = swing
  swing = reduce.matches ? 0 : Math.max(0, Math.min(1, swing + ((media.paused || !s.wave ? -1 : 1) * (now - last)) / 650))
  last = now
  if (!media.paused || old !== swing || dragging) all('.isle.open').forEach(draw)
  ticking = !!Q('.isle.open') && !document.hidden && (!media.paused || swing > 0)
  if (ticking) requestAnimationFrame(tick)
}
media.onseeked = () => all('.isle').forEach(draw)
window.addEventListener('resize', () => cards())
document.addEventListener('dragstart', (e) => e.preventDefault())
document.addEventListener('selectstart', (e) => e.preventDefault())
// A single reusable lens, redrawn only for a change of shape, wallpaper or size.
const lensFragment = `
precision highp float;
uniform sampler2D picture;
uniform vec2 size, screen;
uniform float topY,attached;
varying vec2 uv;
float sat(float x){return clamp(x,0.,1.);}
vec2 scene(vec2 p){
 p.y=abs(p.y);
 vec2 coord=(p-vec2(.5,.44)*screen)/screen;
 float aspect=screen.x/screen.y/IMAGE_ASPECT;
 return vec2(.5,.44)+coord*min(vec2(1.),vec2(aspect,1./aspect));
}
vec3 tap(vec2 p,float bias){return texture2D(picture,scene(p),bias).rgb;}
void main(){
 vec2 p=(uv-.5)*size;
 float r=min(34.,.5*size.y);
 float lift=attached*r;
 vec2 centre=vec2(0.,-.5*lift);
 vec2 halfBox=(size+vec2(-16.,lift))*.5;
 vec2 local=p-centre;
 vec2 q=abs(local)-halfBox+r;
 vec2 corner=max(q,vec2(0.));
 float len=length(corner);
 vec2 normal=(len>.0001?corner/len:(q.x>q.y?vec2(1.,0.):vec2(0.,1.)))*sign(local);
 float dist=max(0.,r-len-min(max(q.x,q.y),0.));
 float share=mix(1.,smoothstep(0.,min(24.,size.y*.6),uv.y*size.y),attached);
 // Refract only the curved perimeter. All colours come from the scene.
 float band=min(.46*size.y,31.);
 float t=sat(1.-dist/band);
 float offset=band*3.0*t*t*share;
 vec2 screenPoint=p+vec2(screen.x*.5,topY+size.y*.5);
 vec2 sampleAt=screenPoint+normal*offset;
 float bias=mix(2.15,-1.85,smoothstep(.0,.95,t));
 vec2 split=normal*(offset*.033);
 vec3 c=tap(sampleAt,bias);
 c.r=tap(sampleAt+split,bias).r;
 c.b=tap(sampleAt-split,bias).b;
 float grey=dot(c,vec3(.2126,.7152,.0722));
 c=mix(vec3(grey),c,1.26)*(.56+.28*t*t*share);
 gl_FragColor=vec4(clamp(c,0.,1.),1.);
}`
function makeLens() {
  const canvas = document.createElement('canvas')
  const gl = canvas.getContext('webgl', { alpha: false, antialias: false, preserveDrawingBuffer: true })
  if (!gl) return null
  const prog = gl.createProgram()
  function stage(kind, src) {
    const sh = gl.createShader(kind)
    gl.shaderSource(sh, src)
    gl.compileShader(sh)
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) throw Error(gl.getShaderInfoLog(sh))
    gl.attachShader(prog, sh)
  }
  stage(
    gl.VERTEX_SHADER,
    'attribute vec2 pos; varying vec2 uv;void main(){uv=vec2(pos.x,-pos.y)*.5+.5;gl_Position=vec4(pos,0.,1.);}',
  )
  stage(gl.FRAGMENT_SHADER, lensFragment.replace('IMAGE_ASPECT', (wallpaper.width / wallpaper.height).toFixed(8)))
  gl.linkProgram(prog)
  if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) throw Error(gl.getProgramInfoLog(prog))
  gl.useProgram(prog)
  gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer())
  gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW)
  const pos = gl.getAttribLocation(prog, 'pos')
  gl.vertexAttribPointer(pos, 2, gl.FLOAT, false, 0, 0)
  gl.enableVertexAttribArray(pos)
  // A power-of-two pyramid keeps the rim detailed and the centre diffuse.
  const tex = document.createElement('canvas')
  tex.width = 2048
  tex.height = 1024
  tex.getContext('2d').drawImage(wallpaper, 0, 0, tex.width, tex.height)
  const T = gl.TEXTURE_2D
  gl.bindTexture(T, gl.createTexture())
  gl.texImage2D(T, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, tex)
  gl.texParameteri(T, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR)
  gl.texParameteri(T, gl.TEXTURE_WRAP_S, gl.MIRRORED_REPEAT)
  gl.texParameteri(T, gl.TEXTURE_WRAP_T, gl.MIRRORED_REPEAT)
  gl.generateMipmap(T)
  const u = {}
  for (const k of ['size', 'screen', 'topY', 'attached']) u[k] = gl.getUniformLocation(prog, k)
  return {
    canvas,
    draw(w, h, W, H, y, a) {
      const scale = Math.min(2, Math.max(1, window.devicePixelRatio))
      const cw = Math.round(w * scale),
        ch = Math.round(h * scale)
      if (canvas.width != cw) canvas.width = cw
      if (canvas.height != ch) canvas.height = ch
      gl.viewport(0, 0, cw, ch)
      gl.uniform2f(u.size, w, h)
      gl.uniform2f(u.screen, W, H)
      gl.uniform1f(u.topY, y)
      gl.uniform1f(u.attached, a)
      gl.drawArrays(gl.TRIANGLES, 0, 3)
    },
  }
}
let lens
function refract(el) {
  if (!el.isConnected || !wallpaper.naturalWidth || !el.classList.contains('glassy') || !el.frame5) return
  if (!el.classList.contains('liquid')) {
    frosted(el)
    return
  }
  if (lens === undefined) {
    try {
      lens = makeLens()
    } catch (e) {
      console.warn(e)
      lens = null
    }
  }
  const hero = el.parentNode,
    z = +el.style.zoom || 1,
    W = hero.clientWidth / z,
    H = hero.clientHeight / z
  if (!W || !H) return
  const [width, h, y, a] = el.frame5,
    w = width + 16
  if (!lens) {
    softwareLens(el, w, h, W, H, y, a)
    return
  }
  const skin = el.querySelector('.skin')
  if (lens.canvas.parentNode !== skin) {
    lens.canvas.className = 'lens'
    skin.querySelector('canvas').after(lens.canvas)
  }
  lens.draw(w, h, W, H, y, a)
}
// CPU path for browsers without WebGL.
function softwareLens(el, w, h, W, H, y0, a) {
  const skin = el.querySelector('.skin')
  let canvas = skin.querySelector('.lens')
  if (!canvas) {
    canvas = document.createElement('canvas')
    canvas.className = 'lens'
    skin.querySelector('canvas').after(canvas)
  }
  const ctx = canvas.getContext('2d')
  w = Math.round(w)
  h = Math.round(h)
  if (canvas.width != w) canvas.width = w
  if (canvas.height != h) canvas.height = h
  const k = Math.max(W / wallpaper.width, H / wallpaper.height)
  const iw = wallpaper.width * k,
    ih = wallpaper.height * k
  const sw = Math.ceil(iw),
    sh = Math.ceil(ih)
  if (!el.source10 || el.source10.w !== W || el.source10.h !== H) {
    const tmp = document.createElement('canvas')
    tmp.width = sw
    tmp.height = sh
    const g = tmp.getContext('2d')
    g.filter = 'blur(2.6px) saturate(126%)'
    g.drawImage(wallpaper, 0, 0, sw, sh)
    el.source10 = { w: W, h: H, data: g.getImageData(0, 0, sw, sh).data }
  }
  // Mirror the coordinates at the image bounds like the WebGL sampler.
  const mirror = (v, max) => Math.min(max - 1, Math.floor(max - Math.abs(max - Math.abs(v))))
  const bytes = el.source10.data,
    out = ctx.createImageData(w, h),
    r = Math.min(34, h / 2),
    lift = a * r
  for (let j = 0; j < h; j++)
    for (let i = 0; i < w; i++) {
      const x = i + 0.5 - w / 2,
        y = j + 0.5 - h / 2,
        qx = Math.abs(x) - w / 2 + 8 + r,
        qy = Math.abs(y + lift / 2) - (h + lift) / 2 + r
      const len = Math.sqrt(Math.max(qx, 0) ** 2 + Math.max(qy, 0) ** 2)
      const nx = Math.sign(x) * (len ? Math.max(qx, 0) / len : +(qx > qy)),
        ny = Math.sign(y + lift / 2) * (len ? Math.max(qy, 0) / len : +(qy >= qx))
      const inside = Math.max(0, r - len - Math.min(Math.max(qx, qy), 0))
      const band = Math.min(0.46 * h, 31),
        t = Math.max(0, 1 - inside / band)
      const v0 = Math.min(1, (j + 0.5) / Math.min(24, h * 0.6))
      const bend = band * 3.0 * t * t * (1 - a * (1 - v0 * v0 * (3 - 2 * v0)))
      const dst = (j * w + i) * 4,
        light = 0.56 + (0.28 * bend) / (band * 3.0)
      for (let n = 0; n < 3; n++) {
        const ray = bend * (1 + 0.033 * (1 - n))
        const u = mirror(iw / 2 + x + nx * ray, sw),
          v = mirror((ih - H) * 0.44 + Math.abs(y0 + h / 2 + y + ny * ray), sh)
        out.data[dst + n] = bytes[(v * sw + u) * 4 + n] * light
      }
      out.data[dst + 3] = 255
    }
  ctx.putImageData(out, 0, 0)
}

function frosted(el) {
  if (!el.isConnected || !wallpaper.naturalWidth) return
  const p = el.parentNode,
    W = p.clientWidth,
    H = p.clientHeight,
    z = +el.style.zoom || 1,
    w = el.classList.contains('open') ? 496 : 276,
    h = w == 496 ? 280 : 32
  if (!W || !H) return
  const key = [W, H, w, z, s.gap, el.classList.contains('float')].join()
  if (el.dataset.glass == key) return
  el.dataset.glass = key
  const cv = el.querySelector('canvas')
  cv.width = w
  cv.height = h
  const ctx = cv.getContext('2d'),
    tmp = document.createElement('canvas'),
    pad = 54
  tmp.width = w + 2 * pad
  tmp.height = h + 2 * pad
  const g = tmp.getContext('2d'),
    scale = Math.max(W / wallpaper.width, H / wallpaper.height),
    iw = scale * wallpaper.width,
    ih = scale * wallpaper.height
  g.filter = 'blur(9px) saturate(160%) brightness(.54)'
  g.drawImage(
    wallpaper,
    pad + (w - iw / z) / 2,
    pad + ((H - ih) * 0.44) / z - (el.classList.contains('float') ? s.gap : 0),
    iw / z,
    ih / z,
  )
  const a = g.getImageData(0, 0, tmp.width, tmp.height).data,
    b = ctx.createImageData(w, h)
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      const dx = w / 2 - Math.abs(x - w / 2),
        dy = h / 2 - Math.abs(y - h / 2),
        dist = Math.min(dx, dy),
        delta = 44 * Math.pow(Math.max(0, 1 - dist / Math.min(h / 2, 26)), 2)
      const X = Math.round(pad + x + (dx <= dy ? Math.sign(w / 2 - x) * delta : 0)),
        Y = Math.round(pad + y + (dy < dx ? Math.sign(h / 2 - y) * delta : 0)),
        j = (Y * tmp.width + X) * 4,
        k = (y * w + x) * 4
      for (let c = 0; c < 3; c++) b.data[k + c] = a[j + c]
      b.data[k + 3] = 255
    }
  ctx.putImageData(b, 0, 0)
}
