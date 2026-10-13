#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "../include/util/logger.h"
#include "../include/deepseekprovider.h"
#include "../include/chatgptprovider.h"
//#include "../include/geminiprovider.h"
#include "../include/ollamallmprovider.h"
#include "../include/common.h"
#include "../include/chatSDK.h"

void test_logger()
{
    mylog::logger_setting setting;
    setting.async=true;
    setting.file_path="stdout";
    setting.pattern="[%H:%M:%S] [%-7l] %v";
    setting.level=1;
    mylog::init_logger(setting);
    DBG("test logger debug");
    INFO("test logger info");
    WARN("test logger warn");
    ERR("test logger error");
    DBG("debug {}",123);
}

using namespace ai_chat_sdk;
void test_deepseek_message()
{
    DeepSeekProvider provider;
    std::map<std::string,std::string> model_config;
    model_config["base_url"]="https://api.deepseek.com";
    const char* api_key_env = getenv("DEEPSEEK_API_KEY");
    if(!api_key_env)
    {
        ERR("DEEPSEEK_API_KEY environment variable is not set");
        return;
    }
    model_config["api_key"]=std::string(api_key_env);
    //判断api_key的内容是否为空
    if(model_config["api_key"].empty())
    {
        ERR("api_key is empty");
        return;
    }
    provider.init_model(model_config);
    std::vector<Message> messages;
    messages.push_back(Message("user","你是谁"));
    std::map<std::string,std::string> request_param;
    request_param["temperature"]="0.7";
    request_param["max_tokens"]="2048";
    //定义回调函数
    auto callback=[](const std::string& response,bool is_last)
    {
        INFO("response: {}", response);
        if(is_last)
        {
            INFO("is_last");
        }
    };
    std::string response=provider.send_messages_stream(messages,request_param,callback);
    INFO("response: {}", response);
}

void test_chatsdk()
{
    auto sdk = std::make_shared<ai_chat_sdk::ChatSDK>();
    if(sdk==nullptr)
    {
        ERR("ChatSDK::test_chatsdk: failed to create ChatSDK");
        return;
    }
    // 配置支持的模型参数：云模型-deepseek-chat gpt-4o-mini gemini-2.0-flash   Ollama本地接入deepseek-r1:1.5b
    // deepseek-chat
    auto deepseekConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
    if(deepseekConfig==nullptr)
    {
        ERR("ChatSDK::test_chatsdk: failed to create APIConfig");
        return;
    }
    deepseekConfig->model_name = "deepseek-chat";
    deepseekConfig->api_key = std::getenv("DEEPSEEK_API_KEY");
    if(deepseekConfig->api_key.empty())
    {
        ERR("DEEPSEEK_API_KEY is empty");
        return;
    }
    deepseekConfig->temperature = 0.7;
    deepseekConfig->max_tokens = 2048;

    // gpt-4o-mini
    auto chatGPTConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
    if(chatGPTConfig==nullptr)
    {
        ERR("ChatSDK::test_chatsdk: failed to create APIConfig");
        return;
    }
    chatGPTConfig->model_name = "gpt-4o-mini";
    chatGPTConfig->api_key = std::getenv("CHATGPT_API_KEY");
    if(chatGPTConfig->api_key.empty())
    {
        ERR("CHATGPT_API_KEY is empty");
        return;
    }
    chatGPTConfig->temperature = 0.7;
    chatGPTConfig->max_tokens = 2048;

    // gemini-2.0-flash
    auto geminiConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
    if(geminiConfig==nullptr)
    {
        ERR("ChatSDK::test_chatsdk: failed to create APIConfig");
        return;
    }
    geminiConfig->model_name = "gemini-2.0-flash";
    geminiConfig->api_key = std::getenv("GEMINI_API_KEY");
    if(geminiConfig->api_key.empty())
    {
        ERR("GEMINI_API_KEY is empty");
        return;
    }
    geminiConfig->temperature = 0.7;
    geminiConfig->max_tokens = 2048;

    // Ollama本地接入deepseek-r1:1.5b
    auto ollamaConfig = std::make_shared<ai_chat_sdk::OllamaConfig>();
    if(ollamaConfig==nullptr)
    {
        ERR("ChatSDK::test_chatsdk: failed to create OllamaConfig");
        return;
    }
    ollamaConfig->model_name = "qwen2:0.5b";
    ollamaConfig->_modelDesc = "本地部署qwen2:0.5b模型";
    ollamaConfig->_endpoint = "http://localhost:11434";
    ollamaConfig->temperature = 0.7;
    ollamaConfig->max_tokens = 2048;

    std::vector<std::shared_ptr<ai_chat_sdk::Config>> modelConfigs = {
        deepseekConfig, chatGPTConfig, geminiConfig, ollamaConfig
    };

    INFO("init models");
    sdk->initModels(modelConfigs);
    INFO("init models done");

    // 创建会话
    INFO("create session");
    auto sessionId = sdk->createSession(ollamaConfig->model_name);
    if(sessionId.empty())
    {
        ERR("ChatSDK::test_chatsdk: failed to create session");
        return;
    }
    INFO("create session done");

    std::string message;
    std::cout<<">>> ";
    std::getline(std::cin, message);
    auto response = sdk->sendMessage(sessionId, message);
    if(response.empty())
    {
        ERR("ChatSDK::test_chatsdk: failed to send message");
        return;
    }

    std::cout<<">>> ";
    std::getline(std::cin, message);
    response = sdk->sendMessage(sessionId, message);
    if(response.empty())
    {
        ERR("ChatSDK::test_chatsdk: failed to send message");
        return;
    }

    // 获取会话历史消息
    auto messages = sdk->_sessionManager.getHistoryMessages(sessionId);
    for(const auto& msg : messages){
        std::cout<<msg.role<<": "<<msg.content<<std::endl;
    }
    if(messages.empty())
    {
        ERR("ChatSDK::test_chatsdk: failed to get messages");
        return;
    }
}

// void test_chatsdk()
// {
//     std::cout << "=== test_chatsdk start ===" << std::endl;
    
//     auto sdk = std::make_shared<ai_chat_sdk::ChatSDK>();
//     if(sdk==nullptr) {
//         ERR("ChatSDK::test_chatsdk: failed to create ChatSDK");
//         return;
//     }
//     std::cout << "ChatSDK created" << std::endl;
    
//     // 辅助函数：安全获取环境变量
//     auto getEnvSafe = [](const std::string& name) -> std::string {
//         const char* value = std::getenv(name.c_str());
//         if (value == nullptr) {
//             ERR("Environment variable '{}' is not set", name);
//             return "";
//         }
//         std::string result(value);
//         if (result.empty()) {
//             ERR("Environment variable '{}' is empty", name);
//             return "";
//         }
//         INFO("Environment variable '{}' loaded successfully (length: {})", name, result.length());
//         return result;
//     };
    
//     // deepseek-chat
//     auto deepseekConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
//     if(deepseekConfig==nullptr) {
//         ERR("ChatSDK::test_chatsdk: failed to create APIConfig");
//         return;
//     }
//     deepseekConfig->model_name = "deepseek-chat";
//     deepseekConfig->api_key = getEnvSafe("DEEPSEEK_API_KEY");
//     if(deepseekConfig->api_key.empty()) {
//         ERR("DEEPSEEK_API_KEY is empty");
//         return;
//     }
//     deepseekConfig->temperature = 0.7;
//     deepseekConfig->max_tokens = 2048;

//     // gpt-4o-mini
//     auto chatGPTConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
//     if(chatGPTConfig==nullptr) {
//         ERR("ChatSDK::test_chatsdk: failed to create APIConfig");
//         return;
//     }
//     chatGPTConfig->model_name = "gpt-4o-mini";
//     chatGPTConfig->api_key = getEnvSafe("CHATGPT_API_KEY");
//     if(chatGPTConfig->api_key.empty()) {
//         ERR("CHATGPT_API_KEY is empty");
//         return;
//     }
//     chatGPTConfig->temperature = 0.7;
//     chatGPTConfig->max_tokens = 2048;

//     // gemini-2.0-flash
//     auto geminiConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
//     if(geminiConfig==nullptr) {
//         ERR("ChatSDK::test_chatsdk: failed to create APIConfig");
//         return;
//     }
//     geminiConfig->model_name = "gemini-2.0-flash";
//     geminiConfig->api_key = getEnvSafe("GEMINI_API_KEY");
//     if(geminiConfig->api_key.empty()) {
//         ERR("GEMINI_API_KEY is empty");
//         return;
//     }
//     geminiConfig->temperature = 0.7;
//     geminiConfig->max_tokens = 2048;

//     // Ollama本地接入qwen2:0.5b
//     auto ollamaConfig = std::make_shared<ai_chat_sdk::OllamaConfig>();
//     if(ollamaConfig==nullptr) {
//         ERR("ChatSDK::test_chatsdk: failed to create OllamaConfig");
//         return;
//     }
//     ollamaConfig->model_name = "qwen2:0.5b";
//     ollamaConfig->_modelDesc = "本地部署qwen2:0.5b模型";
//     ollamaConfig->_endpoint = "http://localhost:11434";
//     ollamaConfig->temperature = 0.7;
//     ollamaConfig->max_tokens = 2048;

//     std::cout << "All configs created" << std::endl;

//     std::vector<std::shared_ptr<ai_chat_sdk::Config>> modelConfigs = {
//         deepseekConfig, chatGPTConfig, geminiConfig, ollamaConfig
//     };

//     std::cout << "Initializing models..." << std::endl;
//     sdk->initModels(modelConfigs);
//     std::cout << "Models initialized" << std::endl;

//     // 创建会话
//     std::cout << "Creating session..." << std::endl;
//     auto sessionId = sdk->createSession(ollamaConfig->model_name);
//     if(sessionId.empty()) {
//         ERR("ChatSDK::test_chatsdk: failed to create session");
//         return;
//     }
//     std::cout << "Session created: " << sessionId << std::endl;

//     std::string message;
//     std::cout << ">>> ";
//     std::getline(std::cin, message);
    
//     std::cout << "Sending message..." << std::endl;
//     auto response = sdk->sendMessage(sessionId, message);
//     if(response.empty()) {
//         ERR("ChatSDK::test_chatsdk: failed to send message");
//         return;
//     }
//     std::cout << "AI: " << response << std::endl;

//     std::cout << ">>> ";
//     std::getline(std::cin, message);
//     response = sdk->sendMessage(sessionId, message);
//     if(response.empty()) {
//         ERR("ChatSDK::test_chatsdk: failed to send message");
//         return;
//     }
//     std::cout << "AI: " << response << std::endl;

//     std::cout << "=== test_chatsdk end ===" << std::endl;
//     //获取会话历史消息
//     auto messages = sdk->_sessionManager.getHistoryMessages(sessionId);
//     for(const auto& msg : messages){
//         std::cout<<msg.role<<": "<<msg.content<<std::endl;
//     }
//      if(messages.empty())
//      {
//          ERR("ChatSDK::test_chatsdk: failed to get messages");
//          return;
//      }
// }

void test_chatgpt_message();
void test_ollama();

int main()
{
    mylog::logger_setting setting;
    setting.async=true;
    setting.file_path="stdout";
    setting.pattern="[%H:%M:%S] [%-7l] %v";
    setting.level=3;
    mylog::init_logger(setting);
    test_chatsdk();
    return 0;
}

void test_chatgpt_message()
{
    ChatGPTProvider provider;
    std::map<std::string,std::string> model_config;
    model_config["base_url"]="https://api.openai.com";
    const char* api_key_env = getenv("CHATGPT_API_KEY");
    if(!api_key_env)
    {
        ERR("CHATGPT_API_KEY environment variable is not set");
        return;
    }
    model_config["api_key"]=std::string(api_key_env);
    //判断api_key的内容是否为空
    if(model_config["api_key"].empty())
    {
        ERR("CHATGPT_API_KEY is empty");
        return;
    }
    provider.init_model(model_config);
    std::vector<Message> messages;
    messages.push_back(Message("user","你是谁"));
    std::map<std::string,std::string> request_param;
    request_param["temperature"]="0.7";
    request_param["max_tokens"]="2048";
    //定义回调函数
    auto callback=[](const std::string& response,bool is_last)
    {
        INFO("response: {}", response);
        if(is_last)
        {
            INFO("is_last");
        }
    };
    std::string response=provider.send_messages_stream(messages,request_param,callback);
    INFO("response: {}", response);
}  

void test_ollama()
{
    OllamaLLMProvider provider;
    std::map<std::string,std::string> model_config;
    model_config["model_name"]="qwen2:0.5b";
    model_config["model_desc"]="通过ollama本地部署的qwen2:0.5b";
    model_config["endpoint"]="http://localhost:11434";
    provider.init_model(model_config);
    std::vector<Message> messages;
    messages.push_back(Message("user","你是谁"));
    std::map<std::string,std::string> request_param;
    request_param["temperature"]="0.7";
    request_param["max_tokens"]="2048";
    //定义回调函数
    auto callback=[](const std::string& response,bool is_last)
    {
        INFO("response: {}", response);
        if(is_last)
        {
            INFO("is_last");
        }
    };
    std::string response=provider.send_messages_stream(messages,request_param,callback);
    INFO("response: {}", response);
}