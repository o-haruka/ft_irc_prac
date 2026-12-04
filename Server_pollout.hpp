#ifndef SERVER_HPP
#define SERVER_HPP

#include "Client.hpp"
#include "Message.hpp"

#include <string>
#include <vector>
#include <map>


class Server{
public:
    Server(const char *port_str, const char *password);
    ~Server();

    void run();

private:
    // コピー禁止（C++98の定石）
    Server(const Server&);
    Server& operator=(const Server&);

    //TODO シグナルによる安全な停止フラグ
    static volatile sig_atomic_t running_;
    // static void handle_signal_(int signum);
    // static void setup_signals_();

    // --- メンバ変数（サーバーが保持する状態） ---
    int                         port_;
    std::string                 password_;
    int                         listener_fd_;
    std::vector<struct pollfd>  pfds_;
    // std::map<int, std::string>  recv_buffers_;
    // std::map<int, std::string>  send_buffers_;
    std::map<int, Client> clients_;

    // --- メンバ関数（サーバーの裏方処理） ---
    // 1. 起動引数のチェック
    static int         validate_port_(const char* port_str);
    static std::string validate_password_(const char* password);

    // 2. 受付ソケットの準備（元の get_listener_socket）
    void    setup_listener_();
    int     create_listener_socket_();
    void    configure_non_blocking_(int fd);
    void    start_listening_(int fd);

    // 3. 通信イベントの処理（元の各ハンドラ）
    void process_connections_();
    void handle_new_connection_();
    bool handle_client_data_(size_t index); //! &indexにするべき？？
    bool handle_client_write_(size_t index); //! &indexにするべき？？
    void enqueue_send_(int fd, const std::string& data);
    void disconnect_client_(size_t index); //! &indexにするべき？？

    //パース済みメッセージの振り分け
    // void handle_command_(int fd, const Message& msg);
    // コマンド処理
    void handle_command_(int fd, const Message& msg);
    void handle_pass_(Client& client, const std::vector<std::string>& params);
    void handle_nick_(Client& client, const std::vector<std::string>& params);
    void handle_user_(Client& client, const std::vector<std::string>& params);
    void try_register_(Client &client);
    void send_reply_(int fd, const std::string& line);

    // PING / PONG
    void handle_ping_(Client &client, const std::vector<std::string> &params);
};
#endif
