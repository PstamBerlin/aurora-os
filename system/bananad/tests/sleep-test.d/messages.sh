# sleep-test.sh scenario: friends' messages fetched while asleep (message_check_minutes; sourced by sleep-test.sh, after
# its own: its helpers start, stop, ev, wake, asleep, soon, ok and bad). The stand-in for sleep-mail writes down what it
# is asked and how the game and the menu stand meanwhile
MAILLOG=/run/test/mail.log
cat > "$W/sleep-mail" <<'EOF'
#!/bin/sh
echo "$1" >> /run/test/mail.log
[ "$1" = wanted ] && { [ -f /run/test/mail-wanted ]; exit; }
state() { awk '{print $3}' /proc/$1/stat; }
sleep 0.2
echo "game $(state $(cat /run/banana/game.pid)) menu $(state $(cat /run/test/ui.pid)) panels $(cat /sys/class/backlight/backlight0/bl_power)" >> /run/test/mail.log
trap 'echo cut >> /run/test/mail.log; exit 1' TERM
[ -f /run/test/mail-slow ] && { sleep 20 & wait; }
exit 0
EOF
chmod +x "$W/sleep-mail"
export BANANAD_TEST_MAIL="$W/sleep-mail"
echo $UI > /run/test/ui.pid
setsid sleep 600 & MG=$!; sleep 0.1; echo $MG > /run/banana/game.pid
echo Discharging > /sys/class/power_supply/battery/status
echo 60 > /sys/class/power_supply/battery/capacity
echo 0 > /run/test/lid; echo 0 > /sys/class/backlight/backlight0/bl_power
ui_is() { [ "$(awk '{print $3}' /proc/$UI/stat)" = "$1" ]; }
ui_runs() { ! ui_is T; }
looks() { [ "$(grep -c '^look$' $MAILLOG)" = "$1" ]; }

echo "messages 1. asleep, the alarm: a look with dark panels, the game and the menu stopped, and asleep again"
: > $MAILLOG; : > /run/test/mail-wanted; : > /data/banana/logs/sleep.log
start "message_check_minutes = 0.02" "sleep_check_hours = 4"      # 1.2 s
echo 1 > /run/test/lid; ev $EV_SW $SW_LID 1
if asleep; then ok "suspended"; else bad "no suspend"; fi
[ "$(cat /sys/class/rtc/rtc0/wakealarm)" = +2 ] || [ "$(cat /sys/class/rtc/rtc0/wakealarm)" = +1 ] && ok "the alarm is the look's, not the battery check's" || bad "wakealarm $(cat /sys/class/rtc/rtc0/wakealarm)"
sleep 1.3; : > /sys/class/rtc/rtc0/wakealarm; wake
soon looks 1 && ok "it looked" || bad "it didn't look: $(tr '\n' '|' < $MAILLOG)"
if asleep; then ok "asleep again"; else bad "awake after the look ($(bd_state))"; fi
grep -q '^game T menu T panels 4$' $MAILLOG && ok "the game and the menu stopped, the panels dark" || bad "meanwhile: $(tr '\n' '|' < $MAILLOG)"
grep -q 'messages looked for in .* done' /data/banana/logs/sleep.log && ok "logged" || bad "not logged"
echo 0 > /run/test/lid; wake
soon ui_runs && ok "the menu goes on when the lid opens" || bad "the menu is still stopped"
[ "$(awk '{print $3}' /proc/$MG/stat)" != T ] && ok "and the game" || bad "the game is still stopped"
stop

echo "messages 2. the lid opened during a look: awake at once"
: > $MAILLOG; : > /run/test/mail-slow; : > /data/banana/logs/sleep.log
start "message_check_minutes = 0.02"
echo 1 > /run/test/lid; ev $EV_SW $SW_LID 1
asleep && ok "suspended" || bad "no suspend"
sleep 1.3; : > /sys/class/rtc/rtc0/wakealarm; wake
soon looks 1 || bad "it didn't look"
sleep 0.5; echo 0 > /run/test/lid; ev $EV_SW $SW_LID 0
soon grep -q 'awake (lid opened)' /data/banana/logs/sleep.log && ok "awake: the lid" || bad "not awake ($(bd_state))"
grep -q '^cut$' $MAILLOG && ok "the look was told to leave" || bad "the look goes on"
soon ui_runs && ok "the menu goes on" || bad "the menu is still stopped"
[ "$(cat /sys/class/backlight/backlight0/bl_power)" = 0 ] && ok "the panels are lit" || bad "the panels are dark"
rm -f /run/test/mail-slow
stop

echo "messages 3. nothing to wake for (no friends, Wi-Fi off), or turned off: only the battery check's alarm"
rm -f /run/test/mail-wanted; : > $MAILLOG
start "message_check_minutes = 0.02" "sleep_check_hours = 4"
echo 1 > /run/test/lid; ev $EV_SW $SW_LID 1
asleep && ok "suspended" || bad "no suspend"
[ "$(cat /sys/class/rtc/rtc0/wakealarm)" = +14400 ] && ok "no friends: the battery check's alarm" || bad "wakealarm $(cat /sys/class/rtc/rtc0/wakealarm)"
echo 0 > /run/test/lid; wake; stop
: > /run/test/mail-wanted; : > $MAILLOG
start "message_check_minutes = 0" "sleep_check_hours = 4"
echo 1 > /run/test/lid; ev $EV_SW $SW_LID 1
asleep && ok "suspended" || bad "no suspend"
[ "$(cat /sys/class/rtc/rtc0/wakealarm)" = +14400 ] && [ ! -s $MAILLOG ] && ok "turned off: not even asked" || bad "wakealarm $(cat /sys/class/rtc/rtc0/wakealarm), $(tr '\n' '|' < $MAILLOG)"
echo 0 > /run/test/lid; wake; stop

echo "messages 4. a low battery isn't spent on it"
echo 15 > /sys/class/power_supply/battery/capacity; : > $MAILLOG
start "message_check_minutes = 0.02"
echo 1 > /run/test/lid; ev $EV_SW $SW_LID 1
asleep && ok "suspended" || bad "no suspend"
sleep 1.3; : > /sys/class/rtc/rtc0/wakealarm; wake
asleep && looks 0 && ok "asleep again without a look" || bad "at 15%: $(tr '\n' '|' < $MAILLOG)"
echo 0 > /run/test/lid; wake; stop
echo 60 > /sys/class/power_supply/battery/capacity
kill $MG 2>/dev/null || true
rm -f /run/banana/game.pid /run/test/mail-wanted
unset BANANAD_TEST_MAIL
