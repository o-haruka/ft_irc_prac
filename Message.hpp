#ifndef MESSAGE_HPP
#define MESSAGE_HPP

#include <string>
#include <vector>

class Message {
public:
    explicit Message(const std::string& raw_line);
    ~Message();

    // 情報の取得（ゲッター）
    const std::string&              get_prefix() const;
    const std::string&              get_command() const;
    const std::vector<std::string>& get_params() const;

private:
    // パース結果を格納する3つの部品
    std::string              prefix_;
    std::string              command_;
    std::vector<std::string> params_;

    // パース処理の4ステップ（裏方メソッド）
    void remove_crlf_(std::string& data);
    void parse_prefix_(std::string& data);
    void parse_command_(std::string& data);
    void parse_params_(std::string& data);
};

#endif
