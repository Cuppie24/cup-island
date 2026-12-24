#pragma once
// Turns successive "what's playing" snapshots into Host calls: when to show,
// update, alert and end. No WinRT here, so every rule is tested on Linux;
// the SMTC provider only reads Windows and feeds snapshots in.

#include "core/provider.h"
#include "providers/lyrics/lyrics_lookup.h"
#include "providers/media/now_playing.h"

#include <functional>
#include <optional>
#include <string>

namespace cup {

struct MediaSnapshot {
    std::string sessionKey; // which app's session (its AUMID)
    NowPlaying media;
    bool operator==(const MediaSnapshot&) const = default;
};

class MediaPresenter {
public:
    // `lyrics`: how to ask for a song's lyrics (decision 180); none: no lyrics line.
    explicit MediaPresenter(Host& host, LyricsLookup::Fetch lyrics = {});

    // Mirrors the selected session after timeline filtering and session-gap handling.
    std::function<void(const NowPlaying*)> onMediaChanged;
    void start(); // publishes media's panel: its page-row icon and card, there even when nothing plays (decision 165)
    void stop();  // ends what's shown, removes the panel

    // nullopt = no media session at all. What's shown stays for
    // mediaSessionGoneGrace first (decision 074): some apps (Yandex Music)
    // drop their session for a moment on every track change.
    void show(const std::optional<MediaSnapshot>& snapshot);
    // Only the playback of what's shown changed (play/pause, the timeline,
    // shuffle, repeat, which controls work): `playback`'s fields go over the
    // last snapshot's, title and cover kept. Nothing if another session (or
    // none) is shown: the full read brings that (decision 116).
    void showPlayback(const std::string& sessionKey, const NowPlaying& playback);
    // The card's ⏮ or ⏭ was pressed: the track it brings, within mediaSkipQuiet,
    // shows without an alert (decision 189). The user chose it with the card open,
    // and the alert would only come up once the card closed.
    void skipAsked();
    // The volume of a session's app, as just read or set (decision 180);
    // nullopt: it has none to show. Kept for as long as that session is shown.
    void showVolume(const std::string& sessionKey, std::optional<float> volume, bool muted);
    // The pointer came onto or left the card's speaker (`onBar` false) or the volume's bar it
    // opens into: open while it's on either (decision 180).
    void hoverVolume(bool onBar, bool over);
    void closeVolume(); // the card closed: shut, whatever the pointer was on
    void onWake();      // a time asked for has come: a vanished session's grace is over, or the lyrics' page has a new line
    void showLyricsPage(bool show); // the line being sung clicked, or the page's back arrow; the card closing goes back too
    void lyricsScrolled();          // the user scrolled the page themselves: it no longer follows the song, and its sync button says so
    void syncLyricsPage();          // its sync button: scrolled back to the line being sung, and following it again
    void toggleLyrics(); // the card's lyrics button: off, nothing is looked up and no line shown; remembered

    static constexpr const char* kLyricsKey = "lyrics"; // Host::save: "off", or anything else for on
    static constexpr const char* kActivityId = "media.nowPlaying"; // also its panel's (decision 009)

private:
    void end();
    void fill(MediaSnapshot& snapshot); // its lyrics and volume, which the reader doesn't know

    Host& host_;
    std::optional<MediaSnapshot> last_;
    std::optional<Ms> goneSince_; // no session since then; what's shown waits out the grace
    std::optional<Ms> skipAt_;    // the card's last skip, of the session shown: its track comes quietly
    bool hasLyrics_ = false; // a lyrics service was given (before lyrics_: set from the same argument)
    LyricsLookup lyrics_;
    bool lyricsOn_ = true;   // the lyrics button; kept under kLyricsKey
    bool lyricsShown_ = false; // the last song whose lookup ended had lyrics: the next keeps the line's row meanwhile
    bool showing_ = false;     // in show(): a lookup answered at once is already in what's being shown
    std::string volumeOf_;     // the session whose volume this is
    std::optional<float> volume_;
    bool muted_ = false;
    bool volumeOpen_ = false;
    bool speakerHovered_ = false, barHovered_ = false;
    std::optional<Ms> volumeOpenAt_; // the pointer is on the speaker: its bar opens then, if it's still there
    bool lyricsPage_ = false; // the card is the lyrics' page while the song has lyrics
    bool lyricsSynced_ = true; // ...and it follows the line being sung (the user hasn't scrolled it away)
    void armWake();           // the host's one wake: the session's grace, or the page's next line, whichever is first
};

} // namespace cup
