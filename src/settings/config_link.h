#pragma once

// USB serial command channel for the laptop app (desktop/greencar_config.py).
// Text lines; replies start with '$' so the app can ignore normal debug prints.
//   $HELLO                 -> $HELLO GreenCarDash|<version>|<build date>|sim=<0|1>
//   $STATUS                -> $STATUS linked=<0|1> rpm=<n> running=<0|1> driver=<name>
//   $LIST / $LISTDEFAULTS  -> $ITEM key|type|min|max|value|group|label|unit|help ... $END <n>
//                             type: I int, F float, O float or "off", B 0/1, S text
//   $BEGIN                 -> start an edit (copy of the active settings)
//   $SET <key> <value>     -> $OK <key> | $ERR SET <key>: <reason>
//   $SAVE                  -> validate + store + apply: $OK SAVED | $ERR SAVE <reason>
//   $TIME YYYY-MM-DD HH:MM:SS -> set the dash clock (also the old "T ..." command)
// Changes are refused while the engine is running.
void config_link_poll();   // call from loop()
