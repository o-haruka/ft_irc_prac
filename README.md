# 更新状況
12/05(土) 予定  
QUITの実装
参考: [command_quit.md](command_md/command_quit.md)  
- [ ] Channelクラス実装後(※同じチャンネルの他メンバーへ :nick!user@host QUIT :Quit: <reason> を配信する処理)

12/04(金)  
PING / PONG  
クライアントから送られてきたPINGの応答を追加  
参考: [command_ping_pong.md](command_md/command_ping_pong.md)
- [ ] server→clientのPINGも実装するべき？？

12/03(木)  
とりあえず動く認証追加。  
参考: [command_auth.md](command_md/command_auth.md)
- [ ] MOTD（Message of the Day）以降ってどうするんだ

---
_This project has been created as part
of the 42 curriculum by mnirahar, homura._

# Description

# Instructions

# Resources

## homura

### 📚TCP/IPソケットプログラミング

- 第1章 ネットワークとプロトコルの概要
- 第2章 ソケットの基礎
- 第3章 メッセージの作成
- 第5章 ソケットプログラミング
  - 5.1 ソケットオプション
  <!-- - 5.2 シグナル （**必要そう） あとでいいや-->
  - 5.3ノンブロッキングI/O
    - 5.3.1 ノンブロッキングソケット
  - 5.5 多重化
- 第6章 ソケットAPIの舞台
  - 6.1TCPにおけるバッファリング

### 🛜Beej's Guide to Network Programming

[Beej's Guide to Network Programming](https://beej.us/guide/bgnet/html/index-wide.html)

- poll
- blocking

### 🛜Modern IRC Client Protocol

[Modern IRC Client Protocol](https://modern.ircdocs.horse/)  
(RFC 1459/2812を現代の実装に合わせて整理したもの)

### 🛜RFC 1459

[RFC 1459: Internet Relay Chat Protocol](https://www.rfc-editor.org/info/rfc1459/)

- 2.3 Messages
  - 2.3.1 Message format in 'pseudo' BNF
- - 4.1.1 Password message
  - 4.1.2 Nick message
  - 4.1.3 User message

### 🛜RFC 2812

### man page
[POLL](https://linuxjm.sourceforge.io/html/LDP_man-pages/man2/poll.2.html)

## AI Usage
