# 認証

- [認証](#認証)
  - [✅TODO](#todo)
    - [全体](#全体)
    - [PASS](#pass)
    - [NICK](#nick)
    - [USER](#user)
  - [全体像](#全体像)
  - [基本の登録手順](#基本の登録手順)
  - [成功時の応答](#成功時の応答)
  - [注意](#注意)
  - [PASS](#pass-1)
    - [フォーマット](#フォーマット)
  - [NICK](#nick-1)
    - [フォーマット](#フォーマット-1)
  - [USER](#user-1)
    - [フォーマット](#フォーマット-2)
    - [Numeric Replies:](#numeric-replies)
  - [コードに関する疑問とか。。。](#コードに関する疑問とか)
    - [PASS](#pass-2)
    - [NICK](#nick-2)
      - [❓なぜ PASS と違って if (client.is\_registered()) がないのか？](#なぜ-pass-と違って-if-clientis_registered-がないのか)
      - [❓なぜ params.empty() だけでなく params\[0\].empty() も必要なのか](#なぜ-paramsempty-だけでなく-params0empty-も必要なのか)
      - [❓他の人と名前が被っていないか全探索（433）](#他の人と名前が被っていないか全探索433)
        - [2つの条件（\&\&）](#2つの条件)
        - [433（ERR\_NICKNAMEINUSE）の形](#433err_nicknameinuseの形)

## ✅TODO
### 全体
- [ ] PASS firstにするか決める。
- [ ] CAP LS 302 

### PASS
- [ ] 

### NICK
- [ ] 不正文字チェック（432 ERR_ERRONEUSNICKNAME）：ニックネームに # やスペースなど禁止文字が含まれていないか検証する。
- [ ] 名前変更の通知：すでに登録済みの人が名前を変えたとき、:old_nick!user@host NICK :new_nick を本人や同じチャンネルの参加者へ送信して、画面上の表示名を更新してもらう。
- [ ] 

### USER
- [ ]

## 全体像
```
[認証機能を追加したコード]
recv() ─▶ clients[fd] (Clientクラス) ─▶ 1行切り出し
                                          │
                                          ▼
                                 ① パース (Command と Params に分解) //Messageクラス
                                          │
                                          ▼
                                 ② コマンド振り分け
                                    ├─ PASS ──▶ パスワード一致チェック
                                    ├─ NICK ──▶ ニックネーム保存（重複チェック）
                                    ├─ USER ──▶ ユーザー名保存
                                    └─ その他 ─▶ 未登録ならエラー(451)を返す
                                          │
                                          ▼
                                 ③ 登録完了チェック
                                    (PASS済 && NICK済 && USER済 なら 001 を send()!)
```

## 基本の登録手順
1. PASS（オフィシャルでは任意だがft_ircでは必要）
2. NICK
3. USER

**PASS は必須ではないが、送る場合は 必ず NICK / USER より前に送る必要**がある。  
NICK と USER の両方が揃って初めて登録完了となる。  
登録が完了すると、サーバーから 001 RPL_WELCOME が返ってくる。これが登録成功の目印。

## 成功時の応答
| 数値 | 名前 | 内容 |
| --- | --- | --- |
| 001 | RPL_WELCOME | Welcome to the Internet Relay Network <nick>!<user>@<host> |
| 002 | RPL_YOURHOST | サーバー情報 |
| 003 | RPL_CREATED | サーバー作成日 |
| 004 | RPL_MYINFO | バージョンや利用可能なモード |

この後に MOTD（Message of the Day）などが続く。

## 注意
- 登録完了前に JOIN や PRIVMSG などを送ると 451 ERR_NOTREGISTERED が返る。  
- 登録中にサーバーから PING が来ることがある。この場合は即座に PONG を返す必要がある。  

⚠️必要か不明
現代のサーバー（IRCv3対応）では、接続直後に CAP LS 302 を送ってから NICK/USER を送るのが推奨されている。

## PASS
### フォーマット
```Plaintext
PASS <password>
```

## NICK
### フォーマット
```Plaintext
NICK <nickname>
```

## USER
### フォーマット
```Plaintext
USER <username> <mode> <unused> :<realname>
```
### Numeric Replies:
ERR_NEEDMOREPARAMS (461)  
ERR_ALREADYREGISTERED (462)  

## コードに関する疑問とか。。。
### PASS
### NICK
#### ❓なぜ PASS と違って if (client.is_registered()) がないのか？
PASS や USER は一度登録が完了したらやり直せないが、NICKは登録完了後でもいつでも名前を変更できるコマンドだから。
(先頭で登録済みチェックをして弾いてはいけない。)

#### ❓なぜ params.empty() だけでなく params[0].empty() も必要なのか
NICK とだけ送られた場合 → params が空（params.empty() == true）

NICK : のように空の trailing が送られた場合 → params のサイズは 1 だが、中身の params[0] が ""（空文字）になる。  
両方まとめて弾くことで「名前のないユーザー」が作られるのを防ぐ。

|**送られてきた1行**|**params_ の中身（イメージ）**|**params.empty()**|**params[0].empty()**|
|---|---|---|---|
|**`NICK`**|`[]`（箱が0個）|**`true`**|（アクセス不可）|
|**`NICK :`**|`[ "" ]`（空っぽの文字列が入った箱が1個）|**`false`**|**`true`**|



```c++
std::string target = client.get_nickname().empty() ? "*" : client.get_nickname();
```
「まだニックネームが決まっていなければ "*"、すでに名前を持っていれば今の自分のニックネームを宛先にする」という意味。
NICK は**登録前にも登録後にも呼ばれる**ため、どちらの状態でも正しいIRC形式で`431`を返せるようにする。

#### ❓他の人と名前が被っていないか全探索（433）
```c++
const std::string& new_nick = params[0];

    for (std::map<int, Client>::const_iterator it = clients_.begin();
         it != clients_.end(); ++it) {
        if (it->first != client.get_fd() && it->second.get_nickname() == new_nick) {
            std::string target = client.get_nickname().empty() ? "*" : client.get_nickname();
            send_reply_(client.get_fd(),
                ":ft_irc 433 " + target + " " + new_nick + " :Nickname is already in use");
            return;
        }
    }
```

`std::map<int, Client>::const_iterator itclients_` の棚を先頭（`begin()`）から末尾（`end()`）まで1つずつ見て回るための指差し棒。ここでは全員の名前を読むだけで書き換えないため、読み取り専用の `const_iterator` を使用。

##### 2つの条件（&&）  
- `it->first != client.get_fd()`：「自分自身はチェック対象から外す」（`it->first` はそのロッカーの fd）。もし自分がすでに haruka なのに NICK haruka と送り直したとき、これを書いておかないと「自分と被ってる！」と誤爆して `433` になってしまう。

- `it->second.get_nickname() == new_nick`：「他の誰かのニックネームと一致したか」（it->second はその人の Client 本体）。

##### 433（ERR_NICKNAMEINUSE）の形  
Libera.Chat で観察した `:server 433 * test_zzzz :Nickname is already in use` と同じ形で、宛先（target）の後ろに 被ってしまった名前（`new_nick`） を入れて返す。