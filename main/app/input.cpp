#include "app/input.hpp"

#include <esp_timer.h>

#include "audio/volume.hpp"
#include "device/display.hpp"
#include "device/keyboard.hpp"

namespace input {

/**
 * @brief Fn + A / S / D の音量操作を処理する
 *
 * @return 音量のキーで、処理したら true
 */
static bool handleVolumeKey(const keyboard::KeyEvent &ev)
{
    // Fn + A / S / D は、Key::Char の大文字 'A' / 'S' / 'D' に MOD_FN が付いたイベントになる。
    // Shift + A などは MOD_FN が付かないので区別できる
    if (ev.key != keyboard::Key::Char || !(ev.mods & keyboard::MOD_FN)) return false;
    switch (ev.ch) {
    case 'A': volume::up();         return true;
    case 'S': volume::down();       return true;
    case 'D': volume::toggleMute(); return true;
    default:                        return false;
    }
}

/**
 * @brief keyboard のイベントを操作に変換する。変換できるキーでなければ false
 *
 * 選択の移動は、上下キーと vim 風の j / k。
 */
static bool toAction(const keyboard::KeyEvent &ev, Action &out)
{
    using keyboard::Key;
    switch (ev.key) {
    case Key::Down:  out = Action::Next;  return true;
    case Key::Up:    out = Action::Prev;  return true;
    case Key::Enter: out = Action::Enter; return true;
    case Key::Esc:   out = Action::Esc;   return true;
    case Key::Space: out = Action::PlayPause; return true;
    case Key::Right: out = Action::NextTrack; return true;
    case Key::Left:  out = Action::PrevTrack; return true;
    case Key::Char:
        if (ev.ch == 'j') { out = Action::Next; return true; }
        if (ev.ch == 'k') { out = Action::Prev; return true; }
        if (ev.ch == 'l') { out = Action::NextTrack; return true; }
        if (ev.ch == 'h') { out = Action::PrevTrack; return true; }
        if (ev.ch == 'r') { out = Action::Repeat; return true; }
        return false;
    default:
        return false;
    }
}

// バックライトを暗くするまでの時間 [us]。 30秒
static constexpr int64_t kDimAfterUs = 30LL * 1000 * 1000;
// バックライトを消すまでの時間 [us]。 60秒
static constexpr int64_t kOffAfterUs = 60LL * 1000 * 1000;

/**
 * @brief 操作がない時間に応じて、バックライトを暗くする
 *
 * @param[in] pressed キーが押されたか
 * @return true:バックライトを復旧した false:バックライトを復旧していない
 */
static bool updateBacklight(bool pressed)
{
    // バックライトの明るさ
    static display::Backlight level = display::Backlight::Full;
    // 最後にキーが押された時刻 [us]
    static int64_t lastActive = esp_timer_get_time();

    // 現在時刻 [us]。起動からの経過時間
    int64_t now = esp_timer_get_time();

    // キーが押されたとき
    if (pressed) {
        // 最後にキーが押された時刻を更新する
        lastActive = now;
        // 暗い又は消えている状態の場合
        if (level != display::Backlight::Full) {
            // バックライトの明るさを戻す
            level = display::Backlight::Full;
            display::setBacklight(level);
            // バックライトを復旧した
            return true;
        }
        // バックライトを復旧していない
        return false;
    }

    // キー押下されていないとき
    // 最後にキーが押されてからの経過時間を取得
    int64_t idle = now - lastActive;
    // 経過時間から、バックライトの明るさを判断
    // 60 秒以上なら消す、30 秒以上なら暗くする、それ未満なら元の明るさ
    display::Backlight want = idle >= kOffAfterUs ? display::Backlight::Off
                            : idle >= kDimAfterUs ? display::Backlight::Dim
                                                  : display::Backlight::Full;
    // バックライトの明るさが変わった場合
    if (want != level) {
        // バックライトを暗くする
        level = want;
        display::setBacklight(level);
    }
    // バックライトを復旧していない
    return false;
}

bool poll(Action &out)
{
    // キー押下イベント
    keyboard::KeyEvent ev;
    // キー押下イベントを取り出す
    bool pressed = keyboard::poll(ev, 0);
    // バックライトの状態を更新する
    if (updateBacklight(pressed)) return false;
    // キー押下イベントを取り出せなかった場合
    if (!pressed) return false;
    // 音量操作
    if (handleVolumeKey(ev)) return false;
    // キーをアプリケーションの操作に変換する
    return toAction(ev, out);
}

}  // namespace input
