#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>

class Client{
public:
    Client();
    explicit Client(int fd, const std::string& hostname);
    ~Client();

    // 情報の取得（ゲッター）
    int                get_fd() const;
    const std::string& get_hostname() const;
    const std::string& get_nickname() const;
    const std::string& get_username() const;
    const std::string& get_realname() const;
    std::string        get_prefix() const;

    bool is_authenticated() const;
    bool is_registered() const;

    // 情報の設定（セッター）
    void set_nickname(const std::string& nick);
    void set_username(const std::string& user);
    void set_realname(const std::string& real);
    void set_authenticated(bool value);
    void set_registered(bool value);

    // 送受信バッファへのアクセス
    std::string&       recv_buffer();
    const std::string& recv_buffer() const;
    std::string&       send_buffer();
    const std::string& send_buffer() const;

private:
    int         fd_;
    std::string hostname_;
    std::string nickname_;
    std::string username_;
    std::string realname_;
    bool        authenticated_;
    bool        registered_;
    std::string recv_buffer_;
    std::string send_buffer_;
};

#endif
