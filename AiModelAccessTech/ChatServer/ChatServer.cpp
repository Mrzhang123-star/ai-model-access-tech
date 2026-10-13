#include "ChatServer.h"
#include <jsoncpp/json/reader.h>
#include <jsoncpp/json/value.h>
#include <jsoncpp/json/writer.h>

namespace ai_chat_server {

ChatServer::ChatServer(const ServerConfig &config)
    : _config(config)
{
    _chatSDK = std::make_shared<ai_chat_sdk::ChatSDK>();

    auto deepseekConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
    deepseekConfig->model_name = "deepseek-chat";
    deepseekConfig->api_key = config.deepseekAPIKey;
    deepseekConfig->temperature = config.temperature;
    deepseekConfig->max_tokens = config.maxTokens;

    // gpt-4o-mini
    auto chatGPTConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
    chatGPTConfig->model_name = "gpt-4o-mini";
    chatGPTConfig->api_key = config.chatGPTAPIKey;
    chatGPTConfig->temperature = config.temperature;
    chatGPTConfig->max_tokens = config.maxTokens;


    // gemini-2.0-flash
    auto geminiConfig = std::make_shared<ai_chat_sdk::ApiConfig>();
    geminiConfig->model_name = "gemini-2.0-flash";
    geminiConfig->api_key = config.geminiAPIKey;
    geminiConfig->temperature = config.temperature;
    geminiConfig->max_tokens = config.maxTokens;

    // Ollama本地接入deepseek-r1:1.5b
    auto ollamaConfig = std::make_shared<ai_chat_sdk::OllamaConfig>();
    ollamaConfig->model_name = config.ollamaModelName;
    ollamaConfig->_modelDesc = config.ollamaModelDesc;
    ollamaConfig->_endpoint = config.ollamaEndpoint;
    ollamaConfig->temperature = config.temperature;
    ollamaConfig->max_tokens = config.maxTokens;

    std::vector<std::shared_ptr<ai_chat_sdk::Config>> modelConfigs = {
        deepseekConfig, chatGPTConfig, geminiConfig, ollamaConfig
    };

    INFO("start init ChatSDK models...");
    if(!_chatSDK->initModels(modelConfigs)){
        ERR("ChatSDK init Failed!!!");
        return;
    }
    INFO("ChatSDK models init success!!!");

    // 创建http服务器
    _chatServer = std::make_unique<httplib::Server>();
    if(!_chatServer){
        ERR("ChatServer init Failed!!!");
        return;
    }   
}
// 启动服务器
bool ChatServer::start()
{
    if(_isRunning.load()){
        ERR("ChatServer is running!!!");
        return false;
    }
    //设置路由规则
    setHttpRoutes();

    _chatServer->set_mount_point("/", _config.wwwDir.c_str());
    std::thread serverThread([this](){
        _chatServer->listen(_config.host.c_str(), _config.port);
        INFO("ChatServer start on host: {}, port: {}", _config.host, _config.port);
    });
    serverThread.detach();
    _isRunning.store(true);
    INFO("ChatServer start success!!!");
    return true;
}
// 停止服务器
void ChatServer::stop()
{
    if(!_isRunning.load()){
        ERR("ChatServer is not running!!!");
        return;
    }
    if(_chatServer){
        _chatServer->stop();
    }
    _isRunning.store(false);
    INFO("ChatServer stop success!!!");
}            
// 是否正在运行
bool ChatServer::isRunning()const
{
    return _isRunning.load();
}
// 构造响应
std::string ChatServer::buildResponse(const std::string &message, bool success)
{
    Json::Value responseJson;
    responseJson["success"] = success;
    responseJson["message"] = message;

    // 序列化
    Json::StreamWriterBuilder writerBuilder;
    return Json::writeString(writerBuilder, responseJson);
}   
// 处理创建会话请求
void ChatServer::handleCreateSessionRequest(const httplib::Request &request,
                                httplib::Response &response)
{
    Json::Value requestJson;
    Json::Reader reader;
    if(!reader.parse(request.body, requestJson)){
        std::string errorJsonStr = buildResponse("parse request body failed, json format error");
        response.status = 400; // 客户端发送的请求有语法错误，服务器无法理解或处理该请求
        response.set_content(errorJsonStr, "application/json");
        return;
    }

    //获取请求内容
    std::string modelname=requestJson.get("model","deepseek-chat").asString();

    //创建会话
    // 创建会话
    std::string sessionID = _chatSDK->createSession(modelname);
    if(sessionID.empty()){
        std::string errorJsonStr = buildResponse("create session failed");
        response.status = 500; // 服务器内部错误，无法完成请求
        response.set_content(errorJsonStr, "application/json");
        return;
    }

    Json::Value dataJson;
    dataJson["session_id"] = sessionID;
    dataJson["model"] = modelname;

    Json::Value responseJson;
    responseJson["success"] = true;
    responseJson["message"] = "create session successed";
    responseJson["data"] = dataJson;

    Json::StreamWriterBuilder writerBuilder;
    std::string responseJsonStr = Json::writeString(writerBuilder, responseJson);
    response.set_content(responseJsonStr, "application/json");
    response.status = 200; // 成功
}
// 处理获取会话列表请求
void ChatServer::handleGetSessionListsRequest(const httplib::Request &request,
                                  httplib::Response &response)
{
    //获取会话列表
    std::vector<std::string> sessionIds = _chatSDK->getSessionLists();
    //获取session信息
    Json::Value data_array(Json::arrayValue);
    for(const auto &sessionId : sessionIds){
        auto session = _chatSDK->getSession(sessionId);
        if(session)
        {
            Json::Value dataJson;
            dataJson["id"]=sessionId;
            dataJson["model"]=session->model_name;
            dataJson["created_at"]=static_cast<int64_t>(session->created_at);
            dataJson["updated_at"]=static_cast<int64_t>(session->updated_at);
            dataJson["message_count"]=session->messages.size();
            if(!session->messages.empty()){
                dataJson["first_user_message"]=session->messages.front().content;
            }
            data_array.append(dataJson);
        }
    }
    // 构建响应体
    Json::Value responseJson;
    responseJson["success"] = true;
    responseJson["message"] = "get session lists success";
    responseJson["data"] = data_array;

    // 序列化
    Json::StreamWriterBuilder writerBuilder;
    std::string responseJsonStr = Json::writeString(writerBuilder, responseJson);

    response.status = 200; // 成功
    response.set_content(responseJsonStr, "application/json");
}
// 处理获取模型列表请求
void ChatServer::handleGetModelListsRequest(const httplib::Request &request,
                                httplib::Response &response)
{
    //获取模型列表
    std::vector<ai_chat_sdk::ModelInfo> modelInfos = _chatSDK->getAvailableModels();
    Json::Value data_array(Json::arrayValue);
    for(const auto& modelInfo : modelInfos){
        Json::Value dataJson;
        dataJson["name"]=modelInfo._name;
        dataJson["desc"]=modelInfo._desc;
        data_array.append(dataJson);
    }
    // 构建响应体
    Json::Value responseJson;
    responseJson["success"] = true;
    responseJson["message"] = "get model lists success";
    responseJson["data"] = data_array;

    // 序列化
    Json::StreamWriterBuilder writerBuilder;
    std::string responseJsonStr = Json::writeString(writerBuilder, responseJson);

    response.status = 200; // 成功
    response.set_content(responseJsonStr, "application/json");
}
// 处理删除会话请求
void ChatServer::handleDeleteSessionRequest(const httplib::Request &request,
                                httplib::Response &response)
{
    std::string sessionId = request.matches[1];
    bool ret = _chatSDK->deleteSession(sessionId);
    if(ret){
        std::string responseJsonStr = buildResponse("delete session success", true);
        response.status = 200; 
        response.set_content(responseJsonStr, "application/json");
    }else{
        std::string errorJsonStr = buildResponse("delete session failed, session not found");
        response.status = 404;  // 会话不存在
        response.set_content(errorJsonStr, "application/json");
    }
}
// 处理获取历史消息请求
void ChatServer::handleGetHistoryMessagesRequest(const httplib::Request &request,
                                     httplib::Response &response)
{
    std::string sessionId = request.matches[1];
    auto session=_chatSDK->getSession(sessionId);
    if(!session)
    {
        std::string errorJsonStr = buildResponse("session not found");
        response.status = 404;  // 会话不存在
        response.set_content(errorJsonStr, "application/json");
        return;
    }
    Json::Value data_array(Json::arrayValue);
    for(const auto& message : session->messages){
        Json::Value dataJson;
        dataJson["id"]=message.id;
        dataJson["role"]=message.role;
        dataJson["content"]=message.content;
        dataJson["timestamp"]=static_cast<int64_t>(message.timestamp);
        data_array.append(dataJson);
    }
    // 构建响应体
    Json::Value responseJson;
    responseJson["success"] = true;
    responseJson["message"] = "get history messages success";
    responseJson["data"] = data_array;

    // 序列化
    Json::StreamWriterBuilder writerBuilder;
    std::string responseJsonStr = Json::writeString(writerBuilder, responseJson);

    response.status = 200; // 成功
    response.set_content(responseJsonStr, "application/json");
}
// 处理发送消息请求-全量返回
void ChatServer::handleSendMessageRequest(const httplib::Request &request,
                              httplib::Response &response)
{
    Json::Value requestJson;
    Json::Reader reader;
    if(!reader.parse(request.body, requestJson))
    {
        std::string errorJsonStr = buildResponse("invalid request body");
        response.status = 400;  // 无效请求体
        response.set_content(errorJsonStr, "application/json");
        return;
    }
    std::string sessionId = requestJson["session_id"].asString();
    std::string message = requestJson["message"].asString();
    if(sessionId.empty()||message.empty()){
        std::string errorJsonStr = buildResponse("invalid request body, session_id or message is empty");
        response.status = 400;  // 无效请求体
        response.set_content(errorJsonStr, "application/json");
        return;
    }

    std::string ret = _chatSDK->sendMessage(sessionId, message);
    if(ret.empty()){
        std::string errorJsonStr = buildResponse("send message failed, please check session and model configuration");
        response.status = 500;  // 服务器内部错误
        response.set_content(errorJsonStr, "application/json");
        return;
    }
    Json::Value dataJson;
    dataJson["session_id"] = sessionId;
    dataJson["response"] = ret;
    dataJson["data"]["assistant_message"] = ret;

    // 构建响应体
    Json::Value responseJson;
    responseJson["success"] = true;
    responseJson["message"] = "send message success";
    responseJson["data"] = dataJson;

    // 序列化
    Json::StreamWriterBuilder writerBuilder;
    std::string responseJsonStr = Json::writeString(writerBuilder, responseJson);

    response.status = 200; // 成功
    response.set_content(responseJsonStr, "application/json");
}
// 处理发送消息请求-增量返回
void ChatServer::handleSendMessageStreamRequest(const httplib::Request &request,
                                    httplib::Response &response)
{
    Json::Value requestJson;
    Json::Reader reader;
    if(!reader.parse(request.body, requestJson))
    {
        std::string errorJsonStr = buildResponse("invalid request body");
        response.status = 400;  // 无效请求体
        response.set_content(errorJsonStr, "application/json");
        return;
    }
    std::string sessionId = requestJson["session_id"].asString();
    std::string message = requestJson["message"].asString();
    if(sessionId.empty()||message.empty()){
        std::string errorJsonStr = buildResponse("invalid request body, session_id or message is empty");
        response.status = 400;  // 无效请求体
        response.set_content(errorJsonStr, "application/json");
        return;
    }

    response.status = 200; // 成功
    response.set_header("cache-control", "no-cache");
    response.set_header("Access-Control-Allow-Origin", "*");
    response.set_header("Access-Control-Allow-Headers", "*");

    response.set_chunked_content_provider("text/event-stream", [this,sessionId,message](size_t offset, httplib::DataSink& sink)->bool{

        // 只在第一次调用时执行完整逻辑，避免重复发送
        if(offset != 0){
            return false;
        }

        bool clientConnected = true;   // 客户端是否仍然连接
        bool streamClosed = false;     // 是否已经发送过结束标记

        // 写入一个SSE数据帧（payload必须为单行文本）
        auto writeSseRaw = [&](const std::string& payload)->bool{
            if(!clientConnected) return false;
            std::string ssedata = "data: " + payload + "\n\n";
            if(!sink.write(ssedata.c_str(), ssedata.size())){
                clientConnected = false;
                return false;
            }
            return true;
        };
        // 写入模型增量内容：做JSON字符串编码，保证换行等字符不会破坏SSE的单行结构
        auto writeSse = [&](const std::string& data)->bool{
            Json::Value valueJson(data);
            Json::StreamWriterBuilder writerBuilder;
            writerBuilder["indentation"] = "";
            return writeSseRaw(Json::writeString(writerBuilder, valueJson));
        };
        // 结束流：发送 [DONE] 标记（原始标记，不做JSON编码）
        auto closeStream = [&]()->bool{
            if(streamClosed) return true;
            streamClosed = true;
            return writeSseRaw("[DONE]");
        };

        // 回调：处理模型返回的增量数据
        std::function<void(const std::string&, bool)> onChunk =
            [&](const std::string& chunk, bool isLast)->void{
                if(!clientConnected) return;
                if(isLast){
                    closeStream();
                    return;
                }
                if(!chunk.empty()){
                    writeSse(chunk);
                }
            };

        std::string fullResp = _chatSDK->sendMessageStream(sessionId, message, onChunk);

        // 发送失败且流未结束：返回结构化错误信息，让前端能拿到明确原因
        if(fullResp.empty() && clientConnected && !streamClosed){
            Json::Value errJson;
            errJson["error"] = "模型服务不可用，请检查该模型的服务是否正常启动或网络是否可达";
            Json::StreamWriterBuilder writerBuilder;
            writerBuilder["indentation"] = "";
            std::string errStr = Json::writeString(writerBuilder, errJson);
            writeSseRaw(errStr);
            closeStream();
        }

        // 返回false表示结束；必须调用sink.done()写入chunked终止块(0\r\n\r\n)，
        // 否则客户端会收到 "transfer closed with outstanding read data remaining"
        if(clientConnected){
            sink.done();
        }
        return false;
    });
}

// 设置HTTP路由规则
void ChatServer::setHttpRoutes()
{
    _chatServer->Post("/api/session", [this](const httplib::Request& request, httplib::Response& response){
        handleCreateSessionRequest(request, response);
    });
    _chatServer->Get("/api/sessions", [this](const httplib::Request& request, httplib::Response& response){
        handleGetSessionListsRequest(request, response);
    }); 
     _chatServer->Get("/api/models", [this](const httplib::Request& request, httplib::Response& response){
        handleGetModelListsRequest(request, response);
    });
     _chatServer->Delete("/api/session/(.*)", [this](const httplib::Request& request, httplib::Response& response){
        handleDeleteSessionRequest(request, response);
    });
     _chatServer->Get("/api/session/(.*)/history", [this](const httplib::Request& request, httplib::Response& response){
        handleGetHistoryMessagesRequest(request, response);
    });
    _chatServer->Post("/api/message", [this](const httplib::Request& request, httplib::Response& response){
        handleSendMessageRequest(request, response);
    });
    _chatServer->Post("/api/message/async", [this](const httplib::Request& request, httplib::Response& response){
        handleSendMessageStreamRequest(request, response);
    });
}
} // end of namespace ai_chat_server
