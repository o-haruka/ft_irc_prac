#include "Server.hpp"
#include "Client.hpp"
#include "Message.hpp"

#include <cerrno>
// #include <cstdlib>
// #include <cstring>
#include <iostream>
#include <stdexcept>
#include <cctype>   // std::toupper

#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <poll.h>
#include <arpa/inet.h> //inet_ntop()

volatile sig_atomic_t Server::running_ = 1;

// ============================================================
// Signal handling
// ============================================================
// void Server::handle_signal_(int signum) {
//     (void)signum;
//     running_ = 0;
// }

// void Server::setup_signals_() {
//     std::signal(SIGINT, handle_signal_);
//     std::signal(SIGTERM, handle_signal_);
//     std::signal(SIGPIPE, SIG_IGN);
// }

// ============================================================
// Constructor / Destructor
// ============================================================
Server::Server(const char *port_str, const char *password)
:   port_(validate_port_(port_str)),
    password_(validate_password_(password)),
    listener_fd_(-1)
{
    // setup_signals();
    setup_listener_();
}

Server::~Server(){
    for (size_t i = 0; i < pfds_.size(); ++i)
        close(pfds_[i].fd);

    pfds_.clear(); //!clear()ってどんな関数？
    clients_.clear(); // ★ recv_buffers_ と send_buffers_ の代わりにこれ1行！
    // recv_buffers_.clear();
    // send_buffers_.clear();
}

// ============================================================
// Validation
// ============================================================
int Server::validate_port_(const char* port_str) {
    if (port_str == NULL || *port_str == '\0')
        throw std::invalid_argument("Port is empty");

    for (size_t i = 0; port_str[i] != '\0'; ++i) {
        if (port_str[i] < '0' || port_str[i] > '9')
            throw std::invalid_argument("Invalid port number");
    }

    errno = 0;
    char* end = NULL;
    long port = std::strtol(port_str, &end, 10);
    if (errno == ERANGE || end == port_str || *end != '\0' || port < 1 || port > 65535)
        throw std::invalid_argument("Port must be between 1 and 65535");

    return static_cast<int>(port);
}

std::string Server::validate_password_(const char* password) {
    if (password == NULL || *password == '\0')
        throw std::invalid_argument("Password is empty");

    std::string pass(password);
    if (pass.find_first_not_of(" \t\r\n") == std::string::npos)
        throw std::invalid_argument("Password cannot be only whitespace");

    return pass;
}

// ============================================================
// Listener setup
// ============================================================
void Server::setup_listener_() {
    listener_fd_ = create_listener_socket_();
    try{
        configure_non_blocking_(listener_fd_);
        start_listening_(listener_fd_);

        struct pollfd pfd;
        pfd.fd = listener_fd_;
        pfd.events = POLLIN;
        pfd.revents = 0;
        pfds_.push_back(pfd);
    }
    catch (...)
    {
        close(listener_fd_);
        listener_fd_ = -1;
        throw; //!これはどこに戻るの？
    }

    std::cout << "Server listening on port " << port_ << std::endl;
}

int Server::create_listener_socket_(){
    //ソケット作成
    int fd = socket(AF_INET, SOCK_STREAM, 0); //!引数確認すること
    if(fd < 0)
        throw std::runtime_error(std::string("socket failed: ") + std::strerror(errno));

    //オプション設定
    int yes = 1;
    if(setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0){
        int saved_errno = errno;
        close(fd);
        throw std::runtime_error(std::string("setsockopt failed: ") + std::strerror(saved_errno));
    }

    //サーバアドレス
    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port_));

    //アドレス情報とソケットを結びつける
    if(bind(fd, reinterpret_cast<struct sockaddr *>(& addr), sizeof(addr)) < 0){
        int saved_errno = errno;
        close(fd);
        throw std::runtime_error(std::string("bind failed: ") + std::strerror(saved_errno));
    }
    return fd;
}

void Server::configure_non_blocking_(int fd) {
    // ft_irc要件: fcntl は F_SETFL と O_NONBLOCK の組み合わせのみ許可
    if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
        throw std::runtime_error(std::string("fcntl failed: ") + std::strerror(errno));
}

void Server::start_listening_(int fd) {
    if (listen(fd, SOMAXCONN) < 0) //! SOMAXCONNって何？
        throw std::runtime_error(std::string("listen failed: ") + std::strerror(errno));
}

// ============================================================
// Main loop
// ============================================================
void Server::run() {
    while(running_){ //while(1)だとCtrl+C を押した瞬間にOSによってプログラムが強制終了されてしまい、~Server()（デストラクタ）が呼ばれずに終わってしまう。
        int poll_count = poll(&pfds_[0], pfds_.size(), -1);
        if(poll_count < 0){
            if(!running_)
                break;
            throw std::runtime_error(std::string("poll failed: ") + std::strerror(errno));
        }
        process_connections_();
    }
    std::cout << "\nServer shutting down..." << std::endl;
}

// ============================================================
// Connection handling
// ============================================================

//以前のコードでは for (size_t i = 0; i < pfds.size(); ++i) と書き、切断したときに disconnect_client() の中で --i していたが、
//それをやめ、「while を使って、削除しなかったときだけ ++i する」形に変更。
void Server::process_connections_() {
    size_t i = 0;
    while(i < pfds_.size()){
        short revents = pfds_[i].revents;
        if(revents == 0){ //reventsに反応がなければ、次の要素をすぐに見にいく
            ++i;
            continue;
        }

        // 1. リスニングソケット（受付窓口）
        if(pfds_[i].fd == listener_fd_){
            if(revents & (POLLERR | POLLHUP | POLLNVAL))
                throw std::runtime_error("Listener socket error");
            if(revents & POLLIN)
                handle_new_connection_();
            ++i;
            continue;
        }

        // 2. クライアントソケット
        bool removed = false;
        if(revents & (POLLERR | POLLNVAL)){
            disconnect_client_(i);
            removed = true;
        } else {
            //受信
            if(revents & (POLLIN | POLLHUP))
                removed = handle_client_data_(i);
            //切断されていない + 送信可能
            if(!removed && (revents & POLLOUT))
                removed = handle_client_write_(i);
        }

        // 削除されなかったときだけ次へ進む
        if(!removed)
            ++i;
    }
}

void Server::handle_new_connection_() {
    struct sockaddr_in client_addr;
    socklen_t addrlen = sizeof(client_addr);

    int client_fd = accept(listener_fd_, reinterpret_cast<sockaddr *>(&client_addr), &addrlen);
    if(client_fd < 0){
        std::cerr << "accept error: " << std::strerror(errno) << std::endl;
        return; //1人のクライアントの接続受付に失敗したからといって、サーバー全体を落とすべきではない。
    }

    try{
        configure_non_blocking_(client_fd);

        //IPアドレス文字列を作って Client に渡す
        char ip[INET_ADDRSTRLEN];
        const char* ip_str = inet_ntop(AF_INET, &client_addr.sin_addr, ip, sizeof(ip));
        std::string hostname = (ip_str ? ip_str : "unknown");

        // ★ 2つのバッファ初期化が、この1行に集約！
        clients_[client_fd] = Client(client_fd, hostname);
        // recv_buffers_[client_fd] = "";
        // send_buffers_[client_fd] = "";

        struct pollfd pfd;
        pfd.fd = client_fd;
        pfd.events = POLLIN;
        pfd.revents = 0;
        pfds_.push_back(pfd);
        
        std::cout << "New connection from " << (ip_str ? ip_str : "unknown")
                  << " on fd " << client_fd << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Failed to register new client: " << e.what() << std::endl;
        clients_.erase(client_fd); // ★ ここも1行にスッキリ！
        // recv_buffers_.erase(client_fd); //!
        // send_buffers_.erase(client_fd); //!
        close(client_fd);
    }
}

bool Server::handle_client_data_(size_t index) {
    static const size_t MAX_RECV_BUFFER = 4096;
    static const size_t MAX_LINE_LENGTH = 510; // IRC: \r\n を含めて512バイト上限

    char buf[512];
    int sender_fd = pfds_[index].fd;
    ssize_t nbytes = recv(sender_fd, buf, sizeof(buf), 0); //* ssize_t型 エラー時に-1が返るから符号付きの型が必要。

    // 1. 切断 (0) または 受信エラー (< 0)
    if(nbytes <= 0){
        if(nbytes == 0)
            std::cout << "Client fd " << sender_fd << " hung up" << std::endl;
        else
            std::cerr << "recv error on fd " << sender_fd << std::endl;
        disconnect_client_(index);
        return true;//切断があったことをprocess_connections_()に伝える
    }

    // 2. 受信バッファへの追記と、全体サイズの上限チェック
    // std::string &recv_buf = recv_buffers_[sender_fd];
    std::string &recv_buf = clients_[sender_fd].recv_buffer();
    recv_buf.append(buf, static_cast<size_t>(nbytes)); //! なぜsize_tにcast?

    if(recv_buf.size() > MAX_RECV_BUFFER){
        std::cerr << "Client fd " << sender_fd << " recv buffer overflow, disconnecting." << std::endl;
        disconnect_client_(index);
        return true;
    }

    // 3. 改行(\n)ごとに1行ずつ切り出して処理する
    size_t pos;
    while((pos = recv_buf.find('\n')) != std::string::npos){ //'\n'が見つかったら
        std::string line = recv_buf.substr(0, pos);

        //\r の除去：IRCの正式な改行は \r\n なので、末尾に \r が付いていれば削ります。これにより、nc（\n のみ）でも IRC クライアント（\r\n）でも同じように扱えます。
        if(!line.empty() && line[line.size() - 1] == '\r') //最後の文字が'\r'だったら
            line.erase(line.size() - 1); //'\r'を消す

        recv_buf.erase(0, pos + 1); //!なんで+1?→先頭(0)から何文字か。

        //空行（ただの Enter など）は RFC のルール通り無視
        if(line.empty())
            continue;
        
        if(line.size() > MAX_LINE_LENGTH){
            std::cerr << "Client fd " << sender_fd << " line too long, ignoring." << std::endl;
            continue;
        }

        std::cout << "Recv from fd " << sender_fd << ": " << line << std::endl;

        //Messageでパース、コマンド振り分け
        Message msg(line);
        handle_command_(sender_fd, msg);
    }
    return false;
}

bool Server::handle_client_write_(size_t index) {
    int fd = pfds_[index].fd;
    // std::string &out_buf = send_buffers_[fd];
    std::string &out_buf = clients_[fd].send_buffer();

    // 1. 念のための安全装置（空なら監視を切って終了）
    if (out_buf.empty()) {
        pfds_[index].events &= ~POLLOUT;
        return false;
    }

    // 2. 送信を実行（1回だけ）
    ssize_t nbytes = send(fd, out_buf.c_str(), out_buf.size(), 0);
    if (nbytes < 0) {
        std::cerr << "send error on fd " << fd << std::endl;
        disconnect_client_(index);
        return true;
    }

    // 3. 実際に送れた分だけ先頭から削る（部分送信への対応）
    out_buf.erase(0, static_cast<size_t>(nbytes));

    // 4. 全部送り切ったら POLLOUT の監視をOFFにする
    if (out_buf.empty())
        pfds_[index].events &= ~POLLOUT;

    return false;
}

//指定した相手（fd）の送信用ロッカーにデータを積み、poll() に『送れるようになったら教えて（POLLOUT）』と注文を出す
//相手の送信用ロッカー（send_buffer_）に文字列を置き、POLLOUT（送れるようになったら教えて）のスイッチを ON にするだけ。この瞬間はまだ1バイトも send() されない。
void Server::enqueue_send_(int fd, const std::string& data) {
    if(data.empty())
        return;

    std::map<int, Client>::iterator it = clients_.find(fd);
    if (it == clients_.end())
        return;

    it->second.send_buffer() += data;
    // send_buffers_[fd] += data;

    for (size_t i = 0; i < pfds_.size(); ++i){
        if(pfds_[i].fd == fd){
            pfds_[i].events |= POLLOUT;
            break;
        }
    }
}

void Server::disconnect_client_(size_t index) {
    int fd = pfds_[index].fd;
    std::cerr << "Disconnecting fd " << fd << std::endl;
    close(fd);
    clients_.erase(fd); // ★ 送受信バッファも認証情報もこれ1行で全消去！
    // recv_buffers_.erase(fd);
    // send_buffers_.erase(fd);
    pfds_.erase(pfds_.begin() + index);
}

void Server::handle_command_(int fd, const Message& msg) {
    // ① 送信元の Client を名簿から安全に探す
    std::map<int, Client>::iterator it = clients_.find(fd);
    if (it == clients_.end())
        return;

    Client& client = it->second;

    // ② コマンド名と引数を取り出す
    std::string cmd = msg.get_command();
    const std::vector<std::string>& params = msg.get_params();

    // ③ コマンドが空なら無視
    // スペースだけの行（例: "   \r\n"）はコマンドが空になるため無視
    if (cmd.empty())
        return;

    // ④ コマンド名を大文字に統一する
    for (size_t i = 0; i < cmd.size(); ++i)
        cmd[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd[i])));

    //動作確認用ログ（パース結果を表示）
    std::cout << "=============================\n";
    std::cout << "fd: " << fd << "\n";
    std::cout << "cmd: " << cmd << "\n";
    for (size_t i = 0; i < params.size(); ++i)
        std::cout << " param[" << i << "]: " << params[i] << "\n";
    std::cout << "=============================\n\n";

    // コマンドごとの振り分け
    if(cmd == "PASS") {
        handle_pass_(client, params);
    } else if (cmd == "NICK") {
        handle_nick_(client, params);
    } else if (cmd == "USER") {
        handle_user_(client, params);
    } else if (!client.is_registered()) {
        // 登録完了前に他コマンド（JOIN や PRIVMSG 等）が来たら 451 で弾く
        std::string target = client.get_nickname().empty() ? "*" : client.get_nickname();
        send_reply_(fd, ":ft_irc 451 " + target + " :You have not registered");
    } else if (cmd == "PING") {
        handle_ping_(client, params);
    }
    else if (cmd == "PONG")
    {
        // TODO: 仕様上 PONG への返信は不要（将来タイムアウト監視を入れる際にここで時刻更新）
        // handle_pong_();
    // } else if (cmd == "JOIN") {
        //TODO 登録完了後のコマンド（PING / JOIN / PRIVMSG 等をここに追加）
    } else
        std::cout << "Unhandled command: " << cmd << std::endl;
}

void Server::send_reply_(int fd, const std::string& line){
    enqueue_send_(fd, line + "\r\n");
}


// ============================================================
// registration
// ============================================================
//PASSを使うので、必ずNICKとUSERが必要。 → 3つ揃う必要がある。
//PASS  USER  NICKが揃ったかを確認する関数
//成功時に送信される文字列の例):ft_irc 001 haruka :Welcome to the Internet Relay Network haruka!haruka@127.0.0.1\r\n 

//IRC のメッセージ構造に当てはめると、RFC 1459 の 001 RPL_WELCOME の仕様
//*prefix： :ft_irc（このサーバーの名前）
//*command： 001（登録完了の数値応答）
//*params[0]： haruka（宛先のニックネーム）
//*trailing： :Welcome to the Internet Relay Network haruka!haruka@127.0.0.1（本文。末尾の haruka!haruka@127.0.0.1 を client.get_prefix() が自動生成）

void Server::try_register_(Client& client) {
    if(client.is_registered()) //登録済みなら何もしない
        return;

    //PASS コマンドで正しいパスワードが認証済みか（authenticated_ == true）
    //NICK コマンドでニックネームが設定済みか（空文字でないか）
    //USER コマンドでユーザー名が設定済みか（空文字でないか）
    if(client.is_authenticated() &&
        !client.get_nickname().empty() &&
        !client.get_username().empty()) 
    {
        //この瞬間から、handle_command_() にある未登録ブロック（451 エラー）を通過できるようになり、JOIN や PRIVMSG といった通常コマンドが使えるようになる
        client.set_registered(true); //bool registered_;をtrueにする
        send_reply_(
            client.get_fd(), //誰に送るか
            ":ft_irc 001 " + client.get_nickname() + " :Welcome to the Internet Relay Network " + client.get_prefix()
        );
    }
}

//パスワード認証
//フォーマット `PASS <password>`
//引数がなければError処理 → 464 ERR_PASSWDMISMATCH（パスワード不一致）
//① すでに登録済みか（462）→ ② 引数が足りているか（461）→ ③ Server が持つ password_ と一致するか（不一致なら 464）

void Server::handle_pass_(Client& client, const std::vector<std::string>& params) {
    if(client.is_registered()){
        send_reply_(
            client.get_fd(),
            ":ft_irc 462 " + client.get_nickname() + " :You may not reregister" //ERR_ALREADYREGISTERED (462) 
        );
        return;
    }

    if(params.empty()){
        send_reply_(
            client.get_fd(),
            ":ft_irc 461 * PASS :Not enough parameters" //ERR_NEEDMOREPARAMS (461) 
        );
        return;
    }

    //登録前であれば、後から来た PASS の結果で前の結果を毎回上書きする
    if(params[0] == password_) {
        client.set_authenticated(true); //passが合っているサインをつける→Clientクラスauthenticated_ = true
        try_register_(client);
    } else {
        client.set_authenticated(false);  //passが間違っているサインをつける→Clientクラスauthenticated_ = false
        send_reply_(
            client.get_fd(),
            ":ft_irc 464 * :Password incorrect"
        );
    }
}

//ニックネーム設定
//フォーマット `PASS <nickname>`
//? クラシックな仕様では最大9文字。
//主なエラー:
// ERR_NONICKNAMEGIVEN (431)
// ERR_ERRONEUSNICKNAME (432)
// ERR_NICKNAMEINUSE (433)
// ERR_NICKCOLLISION (436)
// * NICK は 登録完了後でもいつでも名前を変更できる コマンドなので、先頭で登録済みチェックをして弾いてはいけない。
void Server::handle_nick_(Client& client, const std::vector<std::string>& params){
    if(params.empty() || params[0].empty()){
        std::string target = client.get_nickname().empty() ? "*" : client.get_nickname();
        send_reply_(client.get_fd(),
            ":ft_irc 431 " + target + " :No nickname given");
        return;
    }

    const std::string &new_nick = params[0];

    // 他のクライアントとニックネームが重複していないかチェック
    for (std::map<int, Client>::const_iterator it = clients_.begin(); it != clients_.end(); ++it){
        if(it->first != client.get_fd() && it->second.get_nickname() == new_nick){
            std::string target = client.get_nickname().empty() ? "*" : client.get_nickname();
            send_reply_(
                client.get_fd(),
                ":ft_irc 433 " + target + " " + new_nick + " :Nickname is already in use"
            );
            return;
        }
    }

    client.set_nickname(new_nick);
    try_register_(client);
}

//ユーザー情報設定
//USER <username> <hostname> <servername> :<realname> の4引数が必要なので、params.size() < 4 なら 461 を返す
void Server::handle_user_(Client& client, const std::vector<std::string>& params) {
    if (client.is_registered()) {
        send_reply_(client.get_fd(),
            ":ft_irc 462 " + client.get_nickname() + " :You may not reregister");
        return;
    }

    if(params.size() < 4){
        std::string target = client.get_nickname().empty() ? "*" : client.get_nickname();
        send_reply_(
            client.get_fd(),
            ":ft_irc 461 " + target + " USER :Not enough parameters"
        );
        return;
    }

    client.set_username(params[0]);
    client.set_realname(params[3]);
    try_register_(client);
}

void Server::handle_ping_(Client& client, const std::vector<std::string>& params) {
    if (params.empty() || params[0].empty()) {
        send_reply_(client.get_fd(),
            ":ft_irc 409 " + client.get_nickname() + " :No origin specified");
        return;
    }

    send_reply_(client.get_fd(), ":ft_irc PONG ft_irc :" + params[0]);
}

