- [PING](#ping)
  - [フォーマット](#フォーマット)
  - [Numeric Replies](#numeric-replies)
- [PONG](#pong)
  - [フォーマット](#フォーマット-1)
  - [Numeric Replies](#numeric-replies-1)
  - [確認テスト(irssi)](#確認テストirssi)
    - [1. 自作ircサーバとして立ち上げておく](#1-自作ircサーバとして立ち上げておく)
    - [2. irssi起動](#2-irssi起動)
    - [3. irssiから接続](#3-irssiから接続)
      - [エッジケース](#エッジケース)

# PING

## フォーマット
```Plaintext
     Command: PING
  Parameters: <token>
```
## Numeric Replies
ERR_NEEDMOREPARAMS (461)  
ERR_NOORIGIN (409)

Deprecated Numeric Reply:  
ERR_NOSUCHSERVER (402)


# PONG
PINGコマンドの応答として使われる。  
クライアントとサーバーの両方で使われる。  
<token>は送られてきたPINGメッセージと同じものにする必要がある。

サーバーの場合は、
**<server>パラメータを必ず送信しなければならず（MUST）**、
クライアントはそれを無視するべき。  
**パラメータにはサーバーの名前を入れる。**

クライアントは <server> パラメータを送信してはいけない（MUST NOT）。

## フォーマット
```Plaintext
     Command: PONG
  Parameters: [<server>] <token>
```

## Numeric Replies
None

## 確認テスト(irssi)
### 1. 自作ircサーバとして立ち上げておく
```bash
make
./ircserv 6667 mypass
```

### 2. irssi起動
クライアントとしてirssiを使う。  
```bash
irssi
```

### 3. irssiから接続
```bash
/connect 127.0.0.1 6667 mypass
```
- Welcome to the Internet Relay Network ... が表示されて接続状態になること
- そのまま少し放置しても（あるいは `/ping` を打っても）サーバーが PONG を返して接続が維持されること

⚠️`/ping 123`のように引数を与えるとirssiのコマンドの仕様により、PRIVMSGとして認識される。

#### エッジケース
- PING foo（コロンなし）  
→:ft_irc PONG ft_irc :foo が返るか

- PING :（空の trailing）  
→409 が返るか

- 分割送信（課題の必須テスト）  
→nc -c 127.0.0.1 6667 で PI → Ctrl+D → NG :hello → Enter とバラバラに送っても正しく PONG が返るか  

