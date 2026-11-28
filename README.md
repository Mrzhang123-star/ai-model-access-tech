# AI Model Access Tech

一个使用 C++17 编写的 AI 聊天服务与多模型接入 SDK。项目将云端大模型与本地 Ollama 模型统一到同一套会话接口下，并提供浏览器聊天页面、REST API、SSE 流式输出和 SQLite 会话持久化。

## 功能特性

- 支持 DeepSeek、OpenAI 和 Google Gemini 云端模型
- 支持通过 Ollama 接入本地模型
- 支持多会话创建、查询、历史记录加载和删除
- 支持普通响应与 SSE 流式响应
- 使用 SQLite 保存会话和消息
- 提供轻量 Web 聊天界面，支持模型选择、Markdown 和代码块展示
- SDK 与服务端分离，可在其他 C++ 项目中复用

## 支持的模型

| 模型名称 | 提供方 | 配置方式 | 默认地址 |
| --- | --- | --- | --- |
| `deepseek-chat` | DeepSeek | `DEEPSEEK_API_KEY` | `https://api.deepseek.com` |
| `gpt-4o-mini` | OpenAI | `CHATGPT_API_KEY` | `https://api.openai.com` |
| `gemini-2.0-flash` | Google Gemini | `GEMINI_API_KEY` | `https://generativelanguage.googleapis.com` |
| 自定义名称 | Ollama | 启动参数 | `http://127.0.0.1:11434` |

模型名称目前由服务端配置决定。云端模型未设置 API Key 时不会初始化。

## 项目结构

```text
.
├── .gitignore
└── AiModelAccessTech
    ├── ChatServer
    │   ├── ChatServer.cpp
    │   ├── ChatServer.h
    │   ├── ChatServer.conf
    │   ├── CMakeLists.txt
    │   ├── main.cpp
    │   └── build
    │       └── www          # Web 聊天页面
    └── sdk
        ├── CMakeLists.txt
        ├── include          # SDK 公共头文件
        └── src              # 模型、会话和 SQLite 实现
```

## 架构

```mermaid
flowchart LR
    Browser[Web 聊天页面] --> Server[ChatServer<br/>HTTP + SSE]
    Server --> SDK[ChatSDK]
    SDK --> DeepSeek[DeepSeek API]
    SDK --> OpenAI[OpenAI API]
    SDK --> Gemini[Gemini API]
    SDK --> Ollama[Ollama]
    SDK --> SQLite[(SQLite<br/>chatDB.db)]
```

`ChatServer` 负责 HTTP 路由、请求校验和流式输出；`ChatSDK` 负责模型注册、会话管理和消息转发；各 Provider 负责适配不同模型服务的协议。

## 环境要求

- Linux 环境
- 支持 C++17 的编译器
- CMake 3.10 或更高版本
- OpenSSL
- cpp-httplib
- JsonCpp
- fmt
- spdlog
- gflags
- SQLite3
- Ollama（仅在接入本地模型时需要）

在 Debian/Ubuntu 上可以安装常用依赖：

```bash
sudo apt update
sudo apt install -y \
  build-essential \
  cmake \
  libssl-dev \
  libcpp-httplib-dev \
  libjsoncpp-dev \
  libfmt-dev \
  libspdlog-dev \
  libgflags-dev \
  libsqlite3-dev
```

不同发行版的软件包名称可能略有差异。

## 构建

服务端依赖 `sdk/build/libai_chat_sdk.a`，因此需要先构建 SDK，再构建服务端。

```bash
cd AiModelAccessTech/sdk
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

SDK 构建完成后，构建聊天服务：

```bash
cd ../ChatServer
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
```

构建产物：

- SDK 静态库：`sdk/build/libai_chat_sdk.a`
- 服务端程序：`ChatServer/build/AIChatServer`

## 配置

### API Key

API Key 通过环境变量读取，不应写入源码或提交到 Git：

```bash
export DEEPSEEK_API_KEY="your-deepseek-key"
export CHATGPT_API_KEY="your-openai-key"
export GEMINI_API_KEY="your-gemini-key"
```

可以只设置实际使用的模型 Key。当前启动校验要求至少提供一个云端 API Key。

### Ollama

安装并启动 Ollama 后，拉取需要使用的模型：

```bash
ollama pull qwen2:0.5b
ollama serve
```

服务端默认使用 `qwen2:0.5b` 和 `http://127.0.0.1:11434`。可以通过启动参数更换模型或地址。

### 启动参数

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| `--host` | `0.0.0.0` | 监听地址 |
| `--port` | `8080` | 监听端口 |
| `--log_level` | `INFO` | 日志级别 |
| `--temperature` | `0.7` | 采样温度，范围为 0.0 到 2.0 |
| `--max_tokens` | `2048` | 最大输出 Token 数 |
| `--config_file` | `./ChatServer.conf` | gflags 配置文件 |
| `--www_dir` | 可执行文件目录下的 `www` | Web 静态资源目录 |
| `--ollama_model_name` | `qwen2:0.5b` | Ollama 模型名称 |
| `--ollama_model_desc` | 内置描述 | Ollama 模型描述 |
| `--ollama_endpoint` | `http://127.0.0.1:11434` | Ollama API 地址 |

参数优先级为：默认值、配置文件、命令行参数。

## 运行

在 `ChatServer` 目录中启动：

```bash
cd AiModelAccessTech/ChatServer

export DEEPSEEK_API_KEY="your-deepseek-key"

./build/AIChatServer \
  --config_file=./ChatServer.conf \
  --www_dir=./build/www
```

默认监听 `0.0.0.0:8080`。本机访问：

```text
http://127.0.0.1:8080
```

也可以直接覆盖配置：

```bash
./build/AIChatServer \
  --port=9000 \
  --temperature=0.5 \
  --max_tokens=1024 \
  --www_dir=./build/www
```

查看帮助：

```bash
./build/AIChatServer --help
```

## Data 与数据库

会话和消息默认保存在当前工作目录下的 `chatDB.db` 中。程序启动时会自动创建数据库表。

数据库包含：

- `sessions`：会话 ID、模型名称、创建时间和更新时间
- `messages`：消息 ID、会话 ID、角色、内容和时间戳

不要将实际用户对话数据库提交到 Git。备份、迁移或删除数据库前，应先确认其中不包含仍需保留的数据。

## HTTP API

所有普通接口使用 JSON，时间戳为 Unix 秒。

### 获取模型列表

```http
GET /api/models
```

```json
{
  "success": true,
  "message": "get model lists success",
  "data": [
    {
      "name": "deepseek-chat",
      "desc": "模型描述"
    }
  ]
}
```

### 创建会话

```http
POST /api/session
Content-Type: application/json
```

```json
{
  "model": "deepseek-chat"
}
```

响应中的 `data.session_id` 用于后续发送消息：

```json
{
  "success": true,
  "message": "create session successed",
  "data": {
    "session_id": "session-id",
    "model": "deepseek-chat"
  }
}
```

### 获取会话列表

```http
GET /api/sessions
```

每个会话包含 `id`、`model`、`created_at`、`updated_at`、`message_count` 和 `first_user_message`。

### 获取历史消息

```http
GET /api/session/{session_id}/history
```

### 删除会话

```http
DELETE /api/session/{session_id}
```

### 发送消息并等待完整响应

```http
POST /api/message
Content-Type: application/json
```

```json
{
  "session_id": "session-id",
  "message": "你好，请介绍一下这个项目"
}
```

响应：

```json
{
  "success": true,
  "message": "send message success",
  "data": {
    "session_id": "session-id",
    "response": "模型完整回复",
    "data": {
      "assistant_message": "模型完整回复"
    }
  }
}
```

### 发送消息并使用流式响应

```http
POST /api/message/async
Content-Type: application/json
```

请求体与 `/api/message` 相同。服务端使用 Server-Sent Events 返回文本增量：

```text
data: "第一段内容"

data: "第二段内容"

data: [DONE]
```

流式响应的媒体类型为 `text/event-stream`。

## cURL 示例

完整调用流程：

```bash
# 1. 查看可用模型
curl -s http://127.0.0.1:8080/api/models

# 2. 创建会话
curl -s http://127.0.0.1:8080/api/session \
  -H 'Content-Type: application/json' \
  -d '{"model":"deepseek-chat"}'

# 3. 流式发送消息，将 SESSION_ID 替换为上一步返回的 session_id
curl -N -s http://127.0.0.1:8080/api/message/async \
  -H 'Content-Type: application/json' \
  -d '{"session_id":"SESSION_ID","message":"你好"}'
```

## 错误码

| 状态码 | 含义 |
| --- | --- |
| `200` | 请求成功 |
| `400` | JSON 无效，或 `session_id`、`message` 为空 |
| `404` | 会话不存在 |
| `500` | 会话创建、模型调用或服务器内部处理失败 |

普通错误响应格式：

```json
{
  "success": false,
  "message": "错误说明"
}
```

## 安全注意事项

当前项目定位为可运行的聊天服务示例，尚未内置完整的公网生产环境能力。

- 不要提交 API Key、用户对话或数据库文件
- 不要将 API Key 输出到日志、截图或错误报告中
- 服务端目前没有内置用户认证、权限控制和 TLS
- 对公网部署时，应使用 Nginx、Caddy 等反向代理提供 HTTPS、访问控制、限流和日志脱敏
- `0.0.0.0` 会监听所有网卡，仅本机使用时可改为 `127.0.0.1`
- 流式接口当前设置了宽松的 CORS 响应头，公网部署前应收紧允许来源
- 生产环境应限制日志中的用户消息、模型请求和响应内容
- 定期轮换模型 API Key，并在模型服务商控制台设置用量告警

## 常见问题

### 启动时提示配置验证失败

检查是否至少设置了一个云端 API Key，并确认 `temperature` 位于 0.0 到 2.0 之间、`max_tokens` 大于 0。

### 页面返回 404

Web 页面必须由 `www_dir` 指向正确的静态资源目录。从仓库现有目录运行时，使用：

```bash
./build/AIChatServer --www_dir=./build/www
```

当前前端资源位于 `ChatServer/build/www`。如果清理整个 `build` 目录，请提前迁移或备份该目录。

### 模型列表为空或会话创建失败

可能是对应 API Key 未设置、Key 无效、模型服务无法连接，或者请求的 Ollama 模型尚未拉取。检查服务启动日志中的模型初始化结果。

### Gemini 流式请求失败

当前 Gemini 流式 Provider 使用本机 `127.0.0.1:7897` 作为代理。如果本机没有该代理，需要修改 Provider 中的代理配置，或改用可访问 Gemini API 的网络环境。

### Ollama 连接失败

确认 Ollama 已运行，且 `--ollama_endpoint` 地址可访问：

```bash
curl http://127.0.0.1:11434/api/tags
```

### 数据库无法写入

确认当前工作目录可写。SQLite 的 `chatDB.db` 会在服务启动时按当前工作目录创建。

## 开发说明

- 服务端入口：`AiModelAccessTech/ChatServer/main.cpp`
- HTTP 路由与 SSE：`AiModelAccessTech/ChatServer/ChatServer.cpp`
- 模型统一接口：`AiModelAccessTech/sdk/include/llmprovider.h`
- SDK 对外接口：`AiModelAccessTech/sdk/include/chatSDK.h`
- 各模型适配器：`AiModelAccessTech/sdk/src/*provider.cc`
- SQLite 会话存储：`AiModelAccessTech/sdk/src/datamanager.cc`

修改 SDK 后，应重新构建 SDK，再重新构建 `ChatServer`，以确保服务端链接到最新的 `libai_chat_sdk.a`。

## 参与贡献

欢迎提交 Issue 或 Pull Request。提交前请确认：

- 不包含任何 API Key、密码、Token 或真实用户对话
- 不提交 `build/`、编译产物或 `*.db` 数据文件
- 变更可以正常构建，并说明验证方式

## 许可证

仓库当前尚未声明开源许可证。在添加 `LICENSE` 文件前，默认保留全部权利。如果计划正式开源，请由版权所有者选择合适的许可证，并在仓库根目录添加对应的 `LICENSE` 文件。
