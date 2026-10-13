# Debug Session: segfault-session

Status: [OPEN]  
Created: 2026-08-18  
Description: 程序运行时发生段错误 (Segmentation Fault)

---

## 症状报告

- **现象**: 运行 SDK 程序直接段错误
- **预期**: 程序正常运行，调用 DeepSeek API 并输出响应
- **复现步骤**: 编译并运行 main 函数

---

## 假设列表 (Falsifiable Hypotheses)

| ID | 假设描述 | 可证伪观察点 |
|----|---------|------------|
| H1 | `getenv("DEEPSEEK_API_KEY")` 返回 nullptr，直接赋值给 std::string 导致段错误 | main.cc:27 行，getenv 返回值检查 |
| H2 | httplib::Client::Post() 请求失败返回 nullptr，代码直接访问 `response->status` 导致段错误 | deepseekprovider.cc:103 行，response 空指针检查 |
| H3 | spdlog logger 创建失败导致 `g_logger` 为 nullptr，首次日志宏调用时段错误 | logger.cc 初始化后 g_logger 是否有效 |
| H4 | Message 构造函数或 vector 操作中的内存问题 | main.cc:30 消息构造 |

---

## 运行时证据收集

### Pre-fix 日志
(待收集)

---

## 根因分析
(待填写)

---

## 修复方案
(待填写)

---

## 验证记录
(待填写)
