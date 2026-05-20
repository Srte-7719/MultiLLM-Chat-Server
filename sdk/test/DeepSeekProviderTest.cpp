#include "../include/model/DeepSeekProvider.h"
#include "../include/util/myLog.h"
#include "../include/core/common.h"
#include <iostream>
#include <string>
#include <map>

using namespace ai_chat_sdk;
using namespace std;

int main() {
    myLog::logger::InitLogger("test_deepseek", "test.log", spdlog::level::info);
    LOG_INFO("========== DeepSeek 独立测试开始 ==========");
    DeepSeekProvider deepseek;

    // 构造配置我们刚刚配置的api
    map<string, string> config;
    config["api_key"] = "sk-cdcc224ca18746b28ce33daf5166a4ba";
    config["endpoint"] = "https://api.deepseek.com";

    // 4. 初始化模型
    deepseek.InitModel(config);
    if (!deepseek.IsAvailable()) {
        LOG_ERR("DeepSeek 初始化失败！");
        return -1;
    }
    LOG_INFO("DeepSeek 初始化成功！");

    cout << "\n===== 测试全量对话 =====" << endl;
    // 构造用户消息
    vector<Message> messages;
    messages.emplace_back("user", "你好，介绍一下你自己");

    // 发送请求
    map<string, string> params;
    string reply = deepseek.SendMessage(messages, params);
    cout << "AI 回复：" << reply << endl;

    // 测试2：流式对话（打字机效果）
    cout << "\n===== 测试流式对话 =====" << endl;
    vector<Message> messages2;
    messages2.emplace_back("user", "写一个C++ Hello World 代码");

    // 流式回调函数
    deepseek.SendMessageStream(messages2, params, [](const string& chunk, bool is_done) {
        if (!is_done) {
            cout << chunk << flush; // 实时打印
        }
        if (is_done) {
            cout << endl;
        }
    });

    LOG_INFO("========== DeepSeek 测试结束 ==========");
    return 0;
}
