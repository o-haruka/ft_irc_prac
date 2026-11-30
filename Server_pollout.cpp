#include "Server_pollout.hpp"

#include <cerrno>
// #include <cstdlib>
// #include <cstring>
#include <iostream>
#include <stdexcept>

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
    int yes;
    if(setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0){
        int saved_errno = errno;
        close(fd);
        throw std::runtime_error(std::string("setsockopt failed: ") + std::strerror(saved_errno));
    }

    //サーバアドレス
    struct sockaddr_in addr;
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

        if(line.empty())
            continue;
        
        if(line.size() > MAX_LINE_LENGTH){
            std::cerr << "Client fd " << sender_fd << " line too long, ignoring." << std::endl;
            continue;
        }

        std::cout << "Recv from fd " << sender_fd << ": " << line << std::endl;

        // 4. 仮動作：他クライアント全員へブロードキャスト
        // （将来ここをコマンド解析・実行に差し替える）
        std::string broadcast = line + "\r\n";
        for (size_t j = 0; j < pfds_.size(); ++j){
            if(pfds_[j].fd != listener_fd_ && pfds_[j].fd != sender_fd)
                enqueue_send_(pfds_[j].fd, broadcast); //!この関数理解してない。
        }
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
