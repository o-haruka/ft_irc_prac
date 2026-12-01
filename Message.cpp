#include "Message.hpp"

// ============================================================
// 1. Constructor / Destructor
// ============================================================
//例 raw_line = ":alice PRIVMSG #42 :Hi all\r\n"
Message::Message(const std::string& raw_line) {
    std::string data = raw_line;

    remove_crlf_(data);
    parse_prefix_(data);
    parse_command_(data);
    parse_params_(data);
}

Message::~Message() {}

// ============================================================
// 2. Getters
// ============================================================
const std::string& Message::get_prefix() const {
    return prefix_;
}

const std::string& Message::get_command() const {
    return command_;
}

const std::vector<std::string>& Message::get_params() const {
    return params_;
}

// ============================================================
// 3. Private Parsing Helpers
// ============================================================
//* 1. \r\nを削除
//data = ":alice PRIVMSG #42 :Hi all\r\n"
//↓
//data = ":alice PRIVMSG #42 :Hi all"

//find_first_of("\r\n")：文字列の中から「\r または \n のどちらかが最初に出てくる位置」を探す。
//❌find("\r\n") だと \n だけの文字列（nc など）を消せない
//⭕️find_first_of("\r\n") なら \r\n でも \n 単体でも一発で改行以降をすべて消せるため安全。

void Message::remove_crlf_(std::string& data){
    size_t pos = data.find_first_of("\r\n"); //!finf_first_of()確認
    if(pos != std::string::npos)
        data.erase(pos);
}

//* 2. 特別ルール：先頭が ':' なら、それは Prefix (送信元情報)
//data = ":alice PRIVMSG #42 :Hi all"
//↓
//data = "PRIVMSG #42 :Hi all"
//(prefix_ = "alice")

//data.substr(1, space_pos - 1)：先頭の :（インデックス 0）を飛ばしてインデックス 1 から切り出す。

//data.substr(1);ってどういう意味？
//→substr(開始位置, 文字数) は、第2引数（文字数）を省略すると「開始位置から末尾まで全部」を切り取る

//clear()とerase()の違いは？
//clear()は全て消す
//erase()は指定範囲を消す(data.erase()（引数なし）でも全消しはできるが、意図を明確にするため関数を使い分けている)
void Message::parse_prefix_(std::string& data){
    if(data.empty() || data[0] != ':')
        return;

    size_t pos_space = data.find(' ');
    if(pos_space != std::string::npos){
        prefix_ = data.substr(1, pos_space - 1); //!なぜ-1??
        data.erase(0, pos_space + 1);
    }else{
        //末尾にスペースがない不正な行の時
        //!elseわからん
        prefix_ = data.substr(1);
        data.clear();
    }
}

//* 3. Command の抽出 (最初のスペースまで)
//PRIVMSG #42 :Hi all
//↓
//#42 :Hi all
//(command_ = "PRIVMSG")
void Message::parse_command_(std::string& data){
    while(!data.empty() && data[0] == ' ') //RFC 1459→スペースは連続してもよい
        data.erase(0, 1);

    if(data.empty())
        return;

    size_t pos_space = data.find(' ');
    if(pos_space != std::string::npos){
        command_ = data.substr(0, pos_space - 1);
        data.erase(0, pos_space + 1);
    } else {
        //!elseわからん
        command_ = data; //QUIT のように引数が無いコマンド
        data.clear();
    }
}

//* 4. パラメータ (Params) の抽出をループで繰り返す
// #42 :Hi all
//↓
// :Hi all
// (params_ = ["#42"])
//↓
// Hi all
// (params_ = ["#42", "Hi all"])
void Message::parse_params_(std::string& data) {
    while(!data.empty()){
        // 余分なスペースが連続していたら読み飛ばす
        if(!data.empty() && data[0] == ' ')
            data.erase(0, 1);
        
        if (data.empty())
            break;
    
        // 先頭が ':' なら、残り全部を1つの引数（trailing）として終了
        if(data[0] == ':'){
            params_.push_back(data.substr(1));
            break;
        }

        // 通常のパラメータ(空白で区切る)
        size_t pos_space = data.find(' ');
        if(pos_space != std::string::npos){
            params_.push_back(data.substr(0, pos_space));
            data.erase(0, pos_space + 1);
        } else {
            params_.push_back(data);
            break;
        }
    }
}
