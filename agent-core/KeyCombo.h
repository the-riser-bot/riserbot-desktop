// 組合鍵字串的解析（agent.schema.json 的 keys 訊息）：小寫鍵名用 + 連接，例如 "win+shift+s"、"volumemute"。
#ifndef RISERBOT_AGENT_KEYCOMBO_H_
#define RISERBOT_AGENT_KEYCOMBO_H_

#include <QString>
#include <QStringList>

// 成功回傳鍵名清單（修飾鍵在前，最後一個是主鍵）；不合法回傳 false 並保持 out 不變。
// 規則：1–4 個鍵；前面的只能是 ctrl shift alt win 且不重複；主鍵是 a-z、0-9、f1–f24，
// 或 enter esc tab space backspace delete home end pageup pagedown left right up down printscreen
// volumemute volumeup volumedown mediaplaypause medianext mediaprev。
bool parseKeyCombo(const QString &text, QStringList *out);

#endif  // RISERBOT_AGENT_KEYCOMBO_H_
