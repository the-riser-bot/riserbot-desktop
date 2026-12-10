// 字型設定：載入嵌入的 Google Sans Flex、Material Symbols Rounded，並設定應用程式的西文與中文字型（與 riserbot-frontend 相同）。
#ifndef RISERBOT_APP_FONTS_H_
#define RISERBOT_APP_FONTS_H_

class QGuiApplication;

// 在建立 QML 引擎之前呼叫一次。字型載入失敗只記錄警告，不中止程式（字會以替代字型顯示）。
void loadAppFonts(QGuiApplication &app);

#endif  // RISERBOT_APP_FONTS_H_
