const $ = (id) => document.getElementById(id),
  Q = (s) => document.querySelector(s),
  all = (s) => [...document.querySelectorAll(s)]
const paths = {
  search: 'M16 16l5 5 M18 10.5a7.5 7.5 0 1 1-15 0 7.5 7.5 0 1 1 15 0',
  display: 'M4 4h16q2 0 2 2v10q0 2-2 2H4q-2 0-2-2V6q0-2 2-2M12 18v3m-4 0h8M8 4v1q0 2 2 2h4q2 0 2-2V4',
  palette: 'M12 2a10 10 0 1 0 0 20c4 0-2-7 4-7h2c6 0 5-13-6-13M6 11h.5M9 7h.5M14 6h.5M17 10h.5',
  music: 'M9 17V5l12-2v12M9 9l12-2M9 17a3.5 3 0 1 0 0 .2M21 15a3.5 3 0 1 0 0 .2',
  keys: 'M4 5h16q2 0 2 2v10q0 2-2 2H4q-2 0-2-2V7q0-2 2-2M6 9h.1m3.9 0h.1m3.9 0h.1m3.9 0h.1M6 12h.1m3.9 0h.1m3.9 0h.1m3.9 0h.1M8 15h8',
  general: 'M3 7h3m5 0h10M3 17h10m5 0h3M11 7a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0M18 17a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0',
  update: 'M21 11a9 9 0 0 0-16-5L3 9m0-5v5h5M3 13a9 9 0 0 0 16 5l2-3m0 5v-5h-5',
  moon: 'M21 13a9 9 0 0 1-10-10 9 9 0 1 0 10 10Z',
  sun: 'M17 12a5 5 0 1 1-10 0 5 5 0 1 1 10 0M12 1v2m0 18v2M1 12h2m18 0h2M4 4l2 2m12 12 2 2M4 20l2-2M18 6l2-2',
  eye: 'M2 12q10-16 20 0-10 16-20 0M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0',
  hide: 'M3 3l18 18M9 5q7-3 13 7l-3 4M5 7l-3 5q6 10 14 6M9 9a4 4 0 0 0 6 6',
  check: 'M4 12l5 5L20 6',
  gap: 'M3 3h18M3 21h18M12 7v10m-3-7 3-3 3 3m-6 4 3 3 3-3',
  tab: 'M5 3h14q2 0 2 2v14q0 2-2 2H5q-2 0-2-2V5q0-2 2-2M3 9h18M8 3v6',
  center: 'M20 12a8 8 0 1 1-16 0 8 8 0 0 1 16 0M12 2v5m0 10v5M2 12h5m10 0h5M12 12h.1',
  wave: 'M3 10v4m4-9v14m5-17v20m5-15v10m4-7v4',
  next: 'M4 5l11 7-11 7zM19 5v14',
  pause: 'M8 5v14M16 5v14',
  prev: 'M20 5 9 12l11 7zM5 5v14',
  glass: 'M12 2 5 12a8 8 0 1 0 14 0zM9 15q0 2 2 2',
  arrow: 'M6 18 18 6M6 6h12v12',
  copy: 'M9 9h12v12H9zM5 15H3V3h12v2',
}
const icon = (k) =>
  '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="' +
  paths[k] +
  '"/></svg>'

const pages = ['Behaviour', 'Appearance', 'Music', 'Shortcuts', 'General', 'Updates'],
  icons = ['display', 'palette', 'music', 'keys', 'general', 'update'],
  styles = ['Notch', 'Floating', 'Hybrid'],
  details = ['Always attached', 'Always floating', 'Floats when expanded'],
  colors = {
    Midnight: [0, 0, 0],
    Grape: [24, 9, 42],
    Lagoon: [3, 26, 33],
    Ember: [38, 10, 5],
    Lime: [11, 27, 6],
    Bubblegum: [40, 5, 28],
    Sapphire: [5, 12, 42],
    Paper: [246, 246, 248],
    Sorbet: [255, 236, 229],
    Mint: [231, 248, 240],
    Lavender: [241, 237, 255],
    Sand: [246, 239, 226],
    Sky: [233, 244, 255],
  },
  keys = ['Open the island', 'Open the activity', 'Search apps and files', 'Toggle island hiding']
let s,
  defaults,
  page = 1,
  record = -1,
  timer
const send = (message) => window.chrome.webview.postMessage(message)
function save(key) {
  const value = key === 'theme' ? Object.keys(colors)[s.theme] : Number(s[key])
  send(key + ':' + value)
}
function safe(value) {
  const span = document.createElement('span')
  span.textContent = value
  return span.innerHTML
}
function notify(t) {
  clearTimeout(timer)
  $('notice').textContent = t
  timer = setTimeout(() => ($('notice').textContent = ''), 2600)
}
$('find').innerHTML = icon('search') + '<input id=q type=search placeholder="Find a setting" aria-label="Find a setting">'
function button(text, act, i = '', cls = '') {
  return '<button class="plain ' + cls + '" data-act="' + act + '">' + (i ? icon(i) : '') + text + '</button>'
}
function seg(k, options) {
  return (
    '<div class=seg>' +
    options
      .map(
        (v, i) =>
          '<button data-set="' +
          k +
          '" data-n="' +
          i +
          '" aria-pressed="' +
          (s[k] === i) +
          '" class="' +
          (s[k] === i ? 'on' : '') +
          '">' +
          v +
          '</button>',
      )
      .join('') +
    '</div>'
  )
}
function toggle(k, label) {
  return (
    '<button role=switch aria-label="' +
    label +
    '" aria-checked="' +
    s[k] +
    '" class="switch ' +
    (s[k] ? 'on' : '') +
    '" data-switch="' +
    k +
    '"></button>'
  )
}
function row(i, n, detail, control) {
  return (
    '<div class=row><span class=ic>' +
    icon(i) +
    '</span><div class=info>' +
    n +
    (detail ? '<p>' + detail + '</p>' : '') +
    '</div><div class=controls>' +
    control +
    '</div></div>'
  )
}
function group(title, body, extra = '') {
  return '<div class=labels><h2>' + title + '</h2>' + extra + '</div><div class=group>' + body + '</div>'
}

function appearance() {
  return (
    '<div class=labels><h2>Island style</h2></div><div class=choices>' +
    styles
      .map(
        (n, i) =>
          '<button class="choice ' +
          (i == s.style ? 'chosen' : '') +
          '" data-style="' +
          i +
          '" aria-pressed="' +
          (i === s.style) +
          '"><span class=photo><span class=miniature><span class=skin></span></span></span><span class=desc><b>' +
          n +
          '<span class=radio>' +
          (i == s.style ? icon('check') : '') +
          '</span></b><small>' +
          details[i] +
          '</small></span></button>',
      )
      .join('') +
    '</div><p class=mobile>' +
    details[s.style] +
    '</p>' +
    group(
      'Position & layout',
      (s.style
        ? row(
            'gap',
            'Floating offset',
            s.style == 2 ? 'Gap above the expanded card' : 'Gap from the top of the screen',
            '<div class=rail><input id=gap type=range aria-label="Floating offset" min=2 max=20 value="' +
              s.gap +
              '"><output id=px>' +
              s.gap +
              ' px</output></div>',
          )
        : '') + row('center', 'Island position', 'Move the island back to the middle', button('Centre island', 'center')),
    ) +
    group(
      'Visibility',
      row('hide', 'Hide when idle', 'Show a thin line when there are no activities', toggle('idle', 'Hide when idle')) +
        row('keys', 'Hide shortcut', 'Toggle hiding from anywhere', button(s.keys[3], 'hidekeys')),
    )
  )
}
function hero() {
  return '<div class="photo hero">' + island(s.style) + '</div>'
}
function themes() {
  return (
    hero() +
    group(
      'Island colours',
      '<div class=palette>' +
        Object.keys(colors)
          .map(
            (n, i) =>
              '<button data-set=theme data-n="' +
              i +
              '" aria-pressed="' +
              (s.theme == i) +
              '" class="sw ' +
              (s.theme == i ? 'on' : '') +
              '"><span class=swatch style="--sw:rgb(' +
              colors[n] +
              ');--tone:rgba(' +
              pal[i].liveColor +
              ')"></span>' +
              n +
              '</button>',
          )
          .join('') +
        '</div>',
    ) +
    group(
      'Island layout',
      row('tab', 'Tab row', 'Pages, search and settings', seg('tabs', ['Top', 'Bottom'])) +
        (s.glassMax
          ? row(
              'glass',
              'Glass effect',
              native.themes[Object.keys(colors)[s.theme]].light
                ? 'Light colours stay solid'
                : s.glass == 2
                  ? 'Uses more GPU and battery'
                  : 'How the wallpaper shows through',
              seg('glass', ['Off', 'Frosted', 'Liquid'].slice(0, s.glassMax + 1)),
            )
          : '') +
        (s.glass ? row('eye', 'Transparency', '', seg('opacity', ['Low', 'Medium', 'High'])) : ''),
    )
  )
}
function music() {
  return (
    hero() +
    group('Playback', row('wave', 'Music wave', 'Animate the progress bar on the music card', toggle('wave', 'Music wave'))) +
    group(
      'Album colours',
      row('palette', 'Colours from music', 'Match the island to the cover', toggle('cover', 'Cover colours')) +
        (s.cover
          ? row('music', 'Use on the pill', 'Match the cover when collapsed', toggle('compact', 'Match cover on pill'))
          : '') +
        row('update', 'Colour fade', 'When the cover changes', seg('fade', ['Slow', 'Medium', 'Fast'])),
    )
  )
}

function shortcutFooter() {
  const unchanged = s.keys.every((key, i) => key === defaults[i])
  const undo = s.undo
  return (
    '<div class="shortcutFooter">' +
    (undo ? '<span role="status">Defaults restored</span>' : '') +
    '<button class="restore" data-act="' +
    (undo ? 'undokeys' : 'resetkeys') +
    '" ' +
    (!undo && unchanged ? 'disabled' : '') +
    '><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M4 4v6h6M4.6 9.6A8 8 0 1 1 5 16"/></svg>' +
    (undo ? 'Undo' : 'Restore defaults') +
    '</button></div>'
  )
}
const iconsForKeys = ['display', 'music', 'search', 'hide']
function shortcuts() {
  return (
    group(
      'Global shortcuts',
      keys
        .map((name, i) =>
          row(
            iconsForKeys[i],
            name,
            record === i ? 'Press Esc to cancel.' : '',
            button(record === i ? 'Press a key combination…' : s.keys[i], 'edit' + i, '', record === i ? 'recording' : ''),
          ),
        )
        .join(''),
    ) +
    shortcutFooter() +
    group(
      'On the island',
      [
        ['Move between items', 'Arrows'],
        ['Next or previous item', 'Tab / Shift + Tab'],
        ['First or last item', 'Home / End'],
        ['Next tab', 'Ctrl + Tab'],
        ['Previous tab', 'Ctrl + Shift + Tab'],
      ]
        .map(([n, k]) => row('keys', n, '', '<kbd>' + k + '</kbd>'))
        .join(''),
    )
  )
}
function general() {
  return (
    group(
      'Startup',
      row('display', 'Start with Windows', 'Launch Cup Island when you sign in', toggle('start', 'Start with Windows')),
    ) +
    group('Support', row('copy', 'Diagnostic logs', 'Copy the latest logs to the clipboard', button('Copy logs', 'logs', 'copy')))
  )
}
function updates() {
  let rows = row(
    'update',
    'Cup Island ' + safe(s.version),
    safe(s.status),
    s.canCheck
      ? button(s.checking ? 'Checking…' : 'Check for updates', 'check', 'update', s.checking ? 'primary busy' : 'primary')
      : '',
  )
  if (s.offer)
    rows += row(
      'update',
      'Version ' + safe(s.offer),
      s.installing ? 'Installing…' : safe(s.problem) || (s.mandatory ? 'Required at the next start' : 'Available to install'),
      s.installing ? '' : button(s.problem ? 'Try again' : 'Update and restart', 'install'),
    )
  if (s.download)
    rows += row('update', 'Download installer', 'Run the installer manually', button('Download', 'download', 'arrow'))
  if (s.offer && s.notes) rows += row('display', 'What’s new', 'Release notes on GitHub', button('View release', 'notes', 'arrow'))
  return group(
    'Cup Island',
    rows + row('display', 'Release history', 'View past versions on GitHub', button('All releases', 'releases', 'arrow')),
  )
}
const renderers = [appearance, themes, music, shortcuts, general, updates]
function dark() {
  const on = s.window === 2 || (!s.window && matchMedia('(prefers-color-scheme: dark)').matches)
  document.body.classList.toggle('dark', on)
  for (const b of all('#night,.previewTheme')) {
    b.setAttribute('aria-pressed', String(on))
    b.title = on ? 'Switch to light mode' : 'Switch to dark mode'
  }
}
function toggleTheme() {
  s.window = document.body.classList.contains('dark') ? 1 : 2
  save('window')
  dark()
}
function cards() {
  if (!s) return
  const el = Q('.hero .isle')
  if (el) paint(el, opened)
  const list = Q('.choices')
  if (list) setupChoices()
}
const reduce = matchMedia('(prefers-reduced-motion: reduce)')
function motion(el, frames, time = 360) {
  if (!reduce.matches) el.animate(frames, { duration: time, easing: 'cubic-bezier(.2,.8,.25,1)' })
}
let previous = ''
function placeSelection(seg) {
  const active = seg.querySelector('.on')
  if (!active) return
  const box = active.getBoundingClientRect()
  seg.style.setProperty('--tabLeft', box.left - seg.getBoundingClientRect().left + 'px')
  seg.style.setProperty('--tabWidth', box.width + 'px')
  if (!seg.classList.contains('ready')) {
    getComputedStyle(seg, '::before').width
    seg.classList.add('ready')
  }
}
const resizeSegments = new ResizeObserver((entries) => {
  for (const seg of new Set(entries.map((e) => e.target.closest('.seg')))) if (seg?.isConnected) placeSelection(seg)
})
function show(content, html, key) {
  let same = previous == key && !key.startsWith('search'),
    old = all('.row').map((r) => [r.querySelector('.info').firstChild.textContent, r.getBoundingClientRect().top])
  previous = key
  const temp = document.createElement('div')
  temp.innerHTML = html
  if (same) {
    // Leave previews in the live tree, including their running timelines and pointer state.
    const live = [...content.children],
      wanted = temp.childElementCount
    ;[...temp.children].forEach((next, i) => {
      const old = live[i]
      if (!old) {
        content.append(next)
        return
      }
      if (old.matches('.hero') && next.matches('.hero')) return
      if (
        (old.matches('.choices') && next.matches('.choices')) ||
        (old.querySelector('.palette') && next.querySelector('.palette'))
      ) {
        const buttons = next.querySelectorAll('button')
        old.querySelectorAll('button').forEach((btn, j) => {
          const fresh = buttons[j]
          btn.className = fresh.className
          btn.setAttribute('aria-pressed', fresh.getAttribute('aria-pressed'))
          if (btn.querySelector('.radio')) btn.querySelector('.radio').innerHTML = fresh.querySelector('.radio').innerHTML
        })
        return
      }
      if (old.matches('.group') && next.matches('.group') && old.querySelector('.seg')) {
        const rows = [...old.children],
          fresh = [...next.children]
        fresh.forEach((row, k) => {
          const existing = rows[k]
          if (!existing) {
            old.append(row)
            return
          }
          const seg = existing.querySelector('.seg')
          const control = row.querySelector('.seg')
          if (seg && control && seg.firstElementChild.dataset.set === control.firstElementChild.dataset.set) {
            const a = existing.querySelector('.info'),
              b = row.querySelector('.info')
            if (a.innerHTML !== b.innerHTML) a.replaceWith(b)
            for (const btn of seg.children) {
              const selected = s[btn.dataset.set] === +btn.dataset.n
              btn.classList.toggle('on', selected)
              btn.setAttribute('aria-pressed', String(selected))
            }
          } else if (existing.outerHTML !== row.outerHTML) existing.replaceWith(row)
        })
        rows.slice(fresh.length).forEach((row) => row.remove())
        return
      }
      if (old.outerHTML !== next.outerHTML) old.replaceWith(next)
    })
    live.slice(wanted).forEach((el) => el.remove())
  } else content.replaceChildren(...temp.childNodes)
  resizeSegments.disconnect()
  for (const seg of all('.seg')) {
    placeSelection(seg)
    for (const button of seg.children) resizeSegments.observe(button)
  }
  if (!same) {
    motion(content.querySelector('.h'), [{ opacity: 0 }, { opacity: 1 }], 160)
  } else
    for (let r of all('.row')) {
      let prev = old.find(([n]) => n == r.querySelector('.info').firstChild.textContent)
      let dy = prev ? prev[1] - r.getBoundingClientRect().top : -12
      if (dy)
        motion(r, [
          { opacity: prev ? 1 : 0, transform: 'translateY(' + dy + 'px)' },
          { opacity: 1, transform: 'none' },
        ])
    }
}
function offset() {
  if ($('gap')) {
    $('px').textContent = s.gap + ' px'
    $('gap').style.setProperty('--pct', ((s.gap - 2) / 18) * 100 + '%')
  }
}
function render() {
  let q = $('q').value.toLowerCase().trim(),
    content = Q('section')
  content.classList.toggle('look', page === 1 && !q)
  Q('nav').innerHTML = pages
    .map(
      (n, i) =>
        (i == 4 ? '<hr>' : '') +
        '<button class="nav ' +
        (!q && page == i ? 'active' : '') +
        '" data-page="' +
        i +
        '">' +
        icon(icons[i]) +
        n +
        '</button>',
    )
    .join('')
  let html = renderers[page]()
  if (q) {
    html = ''
    renderers.forEach((fn, i) => {
      let temp = document.createElement('div')
      temp.innerHTML = fn()
      let matches = [...temp.querySelectorAll('.info,.desc,h2')]
        .map((n) => n.firstChild.textContent || n.textContent)
        .filter((n) => n.toLowerCase().includes(q))
      if (pages[i].toLowerCase().includes(q) || matches.length)
        html += row(icons[i], pages[i], safe(matches.join(' · ')), button('Open', 'goto' + i))
    })
    html = html ? '<div class=group>' + html + '</div>' : '<p class=empty>No matching settings</p>'
  }
  show(
    content,
    '<div class=h><h1>' + (q ? 'Search results' : pages[page]) + '</h1>' + '</div>' + html,
    q ? 'search' + q : String(page),
  )
  dark()
  cards()
  offset()
  if ($('gap')) {
    const gap = $('gap')
    let settle
    gap.oninput = (e) => {
      s.gap = +e.target.value
      offset()
      cards()
      save('gap')
      if (s.style == 2) {
        const el = Q('.choice.chosen')
        el.classList.add('adjusting')
        setupChoices()
        clearTimeout(settle)
        settle = setTimeout(() => {
          el.classList.remove('adjusting')
          setupChoices()
        }, 1000)
      }
    }
  }
}
function go(i) {
  if (i !== 1 && i !== 2) media.pause()
  send('page:' + i)
  opened = i == 1 || i == 2
  page = i
  record = -1
  $('q').value = ''
  render()
  Q('section').scrollTop = 0
}
$('q').oninput = () => {
  if ($('q').value) media.pause()
  if (record >= 0) send('cancel')
  record = -1
  render()
}
$('night').onclick = toggleTheme
document.onclick = async (e) => {
  let b = e.target.closest('button')
  if (!b) return
  let d = b.dataset,
    a = d.act
  if (d.page != null) return go(+d.page)
  if (d.style != null) {
    s.style = +d.style
    save('style')
    render()
    return
  }
  if (d.set || d.switch) {
    let key = d.set || d.switch
    if (['wave', 'cover', 'fade', 'glass', 'opacity', 'theme', 'tabs'].includes(key)) opened = true
    if (key == 'compact') opened = false

    if (['wave', 'cover'].includes(key) && !s[key] && media.paused) startMusic()
    if (key == 'glass' && +d.n > 0 && native.themes[Object.keys(colors)[s.theme]].light) {
      notify('Choose a dark island colour to see glass')
    }
  }
  if (d.set === 'glass' && d.n === '2' && s.glass !== 2) {
    send('glass:2')
    return
  }
  if (d.set) {
    s[d.set] = +d.n
    save(d.set)
    render()
    return
  }
  if (d.switch) {
    let was = s[d.switch]
    s[d.switch] = !was
    save(d.switch)
    render()
    let el = Q('[data-switch="' + d.switch + '"]')
    el.classList.toggle('on', was)
    void el.offsetWidth
    el.classList.toggle('on', !was)
    return
  }
  if (!a) return

  if (a === 'hidekeys') {
    go(3)
    send('edit:3')
    return
  }
  if (a.startsWith('goto')) return go(+a.slice(4))
  if (a.startsWith('edit')) return send('edit:' + a.slice(4))
  send(a)
}
const question = $('liquidQuestion')
question.oncancel = (e) => {
  e.preventDefault()
  send('cancel')
}
let lastModifier,
  lastTap = 0
document.onkeydown = (e) => {
  if (question.open) return
  if (record >= 0) {
    e.preventDefault()
    if (e.repeat) return
    if (['Control', 'Alt', 'Shift', 'Meta'].includes(e.key)) {
      if (e.key !== 'Meta' && e.key === lastModifier && e.timeStamp - lastTap < 400) {
        lastModifier = null
        send('key:Double ' + (e.key === 'Control' ? 'Ctrl' : e.key))
      } else {
        lastModifier = e.key
        lastTap = e.timeStamp
      }
      return
    }
    lastModifier = null
    if (e.key === 'Escape') return send('cancel')
    const key = e.code.replace(/^(Key|Digit)/, '')
    send(
      'key:' +
        [e.ctrlKey ? 'Ctrl' : '', e.altKey ? 'Alt' : '', e.shiftKey ? 'Shift' : '', e.metaKey ? 'Win' : '', key]
          .filter(Boolean)
          .join('+'),
    )
    return
  }
  if (e.ctrlKey && e.key === 'f') {
    e.preventDefault()
    $('q').focus()
  }
  if (e.ctrlKey && e.key === 'Tab') {
    e.preventDefault()
    go((page + (e.shiftKey ? -1 : 1) + pages.length) % pages.length)
  }
  if (e.key === 'Escape' && $('q').value) {
    e.preventDefault()
    $('q').value = ''
    render()
    return
  }
  if (e.key === 'Escape' || (e.ctrlKey && e.key === 'w')) {
    e.preventDefault()
    send('close')
  }
}
window.chrome.webview.addEventListener('message', ({ data }) => {
  if (typeof data === 'string') return notify(data)
  const first = !s
  if (data.note && data.note !== s?.note) notify(data.note)
  data.theme = Math.max(0, Object.keys(colors).indexOf(data.themeName))
  delete data.themeName
  if ($('gap')?.matches(':active')) data.gap = s.gap
  if (data.confirm !== question.open) {
    if (data.confirm) question.showModal()
    else question.close()
  }
  const changed = first || Object.keys(data).some((key) => JSON.stringify(data[key]) !== JSON.stringify(s[key]))
  if (record !== data.record) lastModifier = null
  s = data
  defaults = s.defaults
  record = s.record
  $('version').textContent = s.version ? 'v' + s.version : 'Cup Island'
  if (changed) render()
  if (first) {
    send('painted')
    send('page:' + page)
  }
})
document.addEventListener('DOMContentLoaded', () => send('ready'))
