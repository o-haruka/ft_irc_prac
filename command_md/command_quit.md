# Quitコマンド
QUITコマンドは、クライアントからの接続終了リクエストを受け取り、本人へ ERRORメッセージを返してからソケットを閉じる処理。  

## フォーマット
```Plaintext
    Command: QUIT
 Parameters: [<reason>]
```

## Numeric Replies
None

## QUITの流れ
① handle_quit_()       : ERROR メッセージを送信予約（POLLOUT ON）し、disconnecting_ = true にする
② handle_client_data_(): disconnecting_ を見て while ループを即 break（後続コマンドを無視）
③ 次の poll() (POLLOUT) : handle_client_write_() が ERROR を最後まで send() し切る
④ 送り切った瞬間        : disconnecting_ == true なら disconnect_client_(index) を呼んで安全に切断！

### ❌handle_quit_() の中でいきなり disconnect_client_() を呼ばないようにする。  
handle_quit_() の中でいきなり disconnect_client_() を呼ぶと、2つの問題が起きる。  
- ERROR メッセージが届く前にソケットが閉じてしまう

- handle_client_data_() のループ内でクラッシュする

## 動作確認
| **ツール・操作**                                | **期待される結果**                                                                                        |
| ----------------------------------------- | -------------------------------------------------------------------------------------------------- |
| **`nc`（登録前）**：接続直後に `QUIT`                | `ERROR :Closing Link: * (Quit: )` が届いた直後に接続が切れる                                                    |
| **`nc`（登録後）**：ログイン後に `QUIT :Bye for now!` | `ERROR :Closing Link: haruka (Quit: Bye for now!)` が届いた直後に接続が切れ、サーバーログに `Disconnecting fd ...` が出る |
| **`irssi`**：接続した状態で `/quit Good night`    | `irssi` が `Closing Link: ... (Quit: Good night)` を受け取って綺麗に終了し、サーバーがクラッシュせず動き続ける                    |
