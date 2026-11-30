#include "Client.hpp"

// ============================================================
// 1. Constructor / Destructor
// ============================================================
Client::Client()
    : fd_(-1),
      authenticated_(false),
      registered_(false) {}

Client::Client(int fd, const std::string& hostname)
    : fd_(fd),
      hostname_(hostname),
      authenticated_(false),
      registered_(false) {}

Client::~Client() {}

// ============================================================
// 2. Getters
// ============================================================
int Client::get_fd() const {
    return fd_;
}

const std::string& Client::get_hostname() const {
    return hostname_;
}

const std::string& Client::get_nickname() const {
    return nickname_;
}

const std::string& Client::get_username() const {
    return username_;
}

const std::string& Client::get_realname() const {
    return realname_;
}

std::string Client::get_prefix() const {
    return nickname_ + "!" + username_ + "@" + hostname_;
}

bool Client::is_authenticated() const {
    return authenticated_;
}

bool Client::is_registered() const {
    return registered_;
}

// ============================================================
// 3. Setters
// ============================================================
void Client::set_nickname(const std::string& nick) {
    nickname_ = nick;
}

void Client::set_username(const std::string& user) {
    username_ = user;
}

void Client::set_realname(const std::string& real) {
    realname_ = real;
}

void Client::set_authenticated(bool value) {
    authenticated_ = value;
}

void Client::set_registered(bool value) {
    registered_ = value;
}

// ============================================================
// 4. Buffers
// ============================================================
std::string& Client::recv_buffer() {
    return recv_buffer_;
}

const std::string& Client::recv_buffer() const {
    return recv_buffer_;
}

std::string& Client::send_buffer() {
    return send_buffer_;
}

const std::string& Client::send_buffer() const {
    return send_buffer_;
}
