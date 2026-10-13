// 全局状态
let currentSessionId = null;
let currentModel = null;
let selectedModel = null;  // 新建会话时选择的模型
let isStreaming = false;
let currentAssistantMessageEl = null;
let currentAssistantContent = '';
let menuSessionId = null;   // 小菜单当前对应的会话id

// API 基地址（使用相对路径，适配任意部署环境）
const API_BASE_URL = '';

// DOM 元素
const el = {
    sessionList: document.getElementById('sessionList'),
    welcome: document.getElementById('welcome'),
    chatArea: document.getElementById('chatArea'),
    messages: document.getElementById('messages'),
    messageInput: document.getElementById('messageInput'),
    sendBtn: document.getElementById('sendBtn'),
    charCount: document.getElementById('charCount'),
    currentModel: document.getElementById('currentModel'),
    newChatBtn: document.getElementById('newChatBtn'),
    welcomeNewChatBtn: document.getElementById('welcomeNewChatBtn'),
    modelModal: document.getElementById('modelModal'),
    modelGrid: document.getElementById('modelGrid'),
    cancelModelBtn: document.getElementById('cancelModelBtn'),
    confirmModelBtn: document.getElementById('confirmModelBtn'),
    toast: document.getElementById('toast'),
    sessionMenu: document.getElementById('sessionMenu'),
    sessionMenuDelete: document.getElementById('sessionMenuDelete')
};

// ========== 工具函数 ==========

// 显示提示
function showToast(msg, duration = 2500) {
    el.toast.textContent = msg;
    el.toast.style.display = 'block';
    clearTimeout(el.toast._timer);
    el.toast._timer = setTimeout(() => {
        el.toast.style.display = 'none';
    }, duration);
}

// 格式化时间戳
function formatTime(timestamp) {
    if (!timestamp) return '';
    const d = new Date(timestamp * 1000);
    const pad = n => n.toString().padStart(2, '0');
    return `${d.getFullYear()}-${pad(d.getMonth()+1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}`;
}

// 转义 HTML
function escapeHtml(text) {
    const div = document.createElement('div');
    div.textContent = text;
    return div.innerHTML;
}

// 渲染 markdown（轻量实现，支持代码块、行内代码、换行）
function renderMarkdown(text) {
    if (!text) return '';
    let html = text;
    // 代码块 ```lang\n...```
    html = html.replace(/```(\w*)\n([\s\S]*?)```/g, (match, lang, code) => {
        const escaped = escapeHtml(code.trim());
        return `<pre><button class="copy-btn" onclick="copyCode(this)">复制</button><code class="language-${lang}">${escaped}</code></pre>`;
    });
    // 行内代码 `code`
    html = html.replace(/`([^`]+)`/g, (match, code) => {
        return `<code>${escapeHtml(code)}</code>`;
    });
    // 换行
    html = html.replace(/\n/g, '<br>');
    return html;
}

// 复制代码
function copyCode(btn) {
    const code = btn.parentElement.querySelector('code').textContent;
    navigator.clipboard.writeText(code).then(() => {
        btn.textContent = '已复制';
        setTimeout(() => btn.textContent = '复制', 1500);
    });
}

// 让复制函数全局可访问
window.copyCode = copyCode;

// ========== API 请求 ==========

async function apiRequest(url, options = {}) {
    try {
        const res = await fetch(API_BASE_URL + url, {
            headers: { 'Content-Type': 'application/json' },
            ...options
        });
        const data = await res.json();
        if (!res.ok) {
            throw new Error(data.message || `请求失败 (${res.status})`);
        }
        if (data.success === false) {
            throw new Error(data.message || '请求失败');
        }
        return data;
    } catch (e) {
        showToast(e.message || '网络请求失败，请检查网络连接');
        throw e;
    }
}

// 获取会话列表
async function fetchSessions() {
    try {
        const data = await apiRequest('/api/sessions');
        return data.data || [];
    } catch {
        return [];
    }
}

// 获取模型列表
async function fetchModels() {
    const data = await apiRequest('/api/models');
    return data.data || [];
}

// 创建会话
async function createSession(model) {
    const data = await apiRequest('/api/session', {
        method: 'POST',
        body: JSON.stringify({ model })
    });
    return data.data;
}

// 删除会话
async function deleteSession(sessionId) {
    await apiRequest(`/api/session/${sessionId}`, { method: 'DELETE' });
}

// 获取历史消息
async function fetchHistory(sessionId) {
    const data = await apiRequest(`/api/session/${sessionId}/history`);
    return data.data || [];
}

// 发送消息（流式）
function sendMessageStream(sessionId, message) {
    return new Promise((resolve, reject) => {
        const body = JSON.stringify({ session_id: sessionId, message });
        fetch(API_BASE_URL + '/api/message/async', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body
        }).then(res => {
            if (!res.ok) {
                return res.json().then(data => {
                    reject(new Error(data.message || `请求失败 (${res.status})`));
                });
            }
            const reader = res.body.getReader();
            const decoder = new TextDecoder();
            let buffer = '';

            function readChunk() {
                reader.read().then(({ done, value }) => {
                    if (done) {
                        resolve();
                        return;
                    }
                    buffer += decoder.decode(value, { stream: true });
                    const lines = buffer.split('\n\n');
                    buffer = lines.pop(); // 保留未完成的部分

                    for (const line of lines) {
                        // 跳过帧首可能存在的换行符
                        let startPos = 0;
                        while (startPos < line.length && (line[startPos] === '\n' || line[startPos] === '\r')) {
                            startPos++;
                        }
                        if (!line.startsWith('data:', startPos)) continue;

                        // 注意：这里不能 trim()，否则会丢失内容中的空格
                        let payload = line.slice(startPos + 5);
                        if (payload.charAt(0) === ' ') payload = payload.slice(1); // SSE规范：去掉一个前导空格

                        if (payload === '') continue;
                        if (payload === '[DONE]') {
                            resolve();
                            return;
                        }

                        // 服务端对增量内容做了JSON字符串编码，这里解析还原
                        let parsed;
                        try {
                            parsed = JSON.parse(payload);
                        } catch (e) {
                            parsed = payload; // 兼容未编码的纯文本
                        }

                        if (typeof parsed === 'string') {
                            if (parsed) appendStreamText(parsed);
                        } else if (parsed && typeof parsed === 'object') {
                            if (parsed.error) {
                                reject(new Error(parsed.error));
                                return;
                            }
                            const text = parsed.content || parsed.text || parsed.message;
                            if (text) appendStreamText(text);
                        }
                    }
                    readChunk();
                }).catch(err => {
                    reject(err);
                });
            }
            readChunk();
        }).catch(err => {
            reject(err);
        });
    });
}

// ========== 渲染会话列表 ==========

async function renderSessionList() {
    const sessions = await fetchSessions();
    if (sessions.length === 0) {
        el.sessionList.innerHTML = '<div class="session-empty">暂无历史会话</div>';
        return;
    }

    // 按更新时间排序
    sessions.sort((a, b) => (b.updated_at || 0) - (a.updated_at || 0));

    el.sessionList.innerHTML = sessions.map(s => {
        const title = s.first_user_message || '新对话';
        const time = formatTime(s.updated_at);
        return `
            <div class="session-item ${s.id === currentSessionId ? 'active' : ''}" data-id="${s.id}" data-model="${s.model}">
                <div class="session-title">${escapeHtml(title)}</div>
                <div class="session-meta">
                    <span class="session-model">${escapeHtml(s.model)}</span>
                    <span>${time}</span>
                </div>
                <button class="delete-btn" data-id="${s.id}">...</button>
            </div>
        `;
    }).join('');

    // 绑定点击事件
    el.sessionList.querySelectorAll('.session-item').forEach(item => {
        item.addEventListener('click', (e) => {
            if (e.target.classList.contains('delete-btn')) return;
            const id = item.dataset.id;
            const model = item.dataset.model;
            selectSession(id, model);
        });
    });

    el.sessionList.querySelectorAll('.delete-btn').forEach(btn => {
        btn.addEventListener('click', (e) => {
            e.stopPropagation();
            const rect = btn.getBoundingClientRect();
            showSessionMenu(rect.right, rect.bottom, btn.dataset.id);
        });
    });
}

// 显示会话操作小菜单（对齐到 ... 按钮右下方，并避免超出视口）
function showSessionMenu(x, y, sessionId) {
    menuSessionId = sessionId;
    el.sessionMenu.style.display = 'block';

    const menuRect = el.sessionMenu.getBoundingClientRect();
    let left = x - menuRect.width;   // 右对齐到按钮
    let top = y + 4;

    if (left < 8) left = 8;
    if (top + menuRect.height > window.innerHeight - 8) {
        top = y - menuRect.height - 8;   // 空间不足时改为弹在按钮上方
    }

    el.sessionMenu.style.left = left + 'px';
    el.sessionMenu.style.top = top + 'px';
}

// 隐藏会话操作小菜单
function hideSessionMenu() {
    el.sessionMenu.style.display = 'none';
    menuSessionId = null;
}

// ========== 会话操作 ==========

function showWelcome() {
    el.welcome.style.display = 'flex';
    el.chatArea.style.display = 'none';
}

function showChat() {
    el.welcome.style.display = 'none';
    el.chatArea.style.display = 'flex';
}

// 选择已有会话
async function selectSession(sessionId, model) {
    if (isStreaming) {
        showToast('请等待当前响应完成');
        return;
    }
    currentSessionId = sessionId;
    currentModel = model;
    // 关键：设置 selectedModel，使 sendMessage 检查通过
    selectedModel = model;

    showChat();
    el.currentModel.textContent = `模型: ${model}`;
    el.messages.innerHTML = '';

    // 加载历史消息
    try {
        const history = await fetchHistory(sessionId);
        history.forEach(msg => {
            appendMessage(msg.role, msg.content, msg.timestamp);
        });
    } catch (e) {
        showToast('加载历史消息失败');
    }

    // 更新列表高亮
    renderSessionList();
}

// ========== 新建会话 ==========

async function openModelModal() {
    if (isStreaming) {
        showToast('请等待当前响应完成');
        return;
    }
    try {
        const models = await fetchModels();
        if (models.length === 0) {
            showToast('暂无可选模型');
            return;
        }

        selectedModel = null;
        el.confirmModelBtn.disabled = true;
        el.modelGrid.innerHTML = models.map(m => `
            <div class="model-card" data-name="${escapeHtml(m.name)}">
                <label>
                    <input type="radio" name="model" value="${escapeHtml(m.name)}">
                    <span class="model-name">${escapeHtml(m.name)}</span>
                </label>
                <div class="model-desc">${escapeHtml(m.desc || '')}</div>
            </div>
        `).join('');

        el.modelGrid.querySelectorAll('.model-card').forEach(card => {
            card.addEventListener('click', () => {
                el.modelGrid.querySelectorAll('.model-card').forEach(c => c.classList.remove('selected'));
                card.classList.add('selected');
                card.querySelector('input').checked = true;
                selectedModel = card.dataset.name;
                el.confirmModelBtn.disabled = false;
            });
        });

        el.modelModal.style.display = 'flex';
    } catch (e) {
        showToast('获取模型列表失败');
    }
}

function closeModelModal() {
    el.modelModal.style.display = 'none';
}

async function confirmCreateSession() {
    if (!selectedModel) {
        showToast('请选择一个模型');
        return;
    }
    try {
        const data = await createSession(selectedModel);
        currentSessionId = data.session_id;
        currentModel = data.model;

        showChat();
        el.currentModel.textContent = `模型: ${data.model}`;
        el.messages.innerHTML = '';

        await renderSessionList();
        closeModelModal();
        showToast('会话创建成功');
    } catch (e) {
        showToast('创建会话失败');
    }
}

// ========== 消息操作 ==========

function appendMessage(role, content, timestamp) {
    const msgDiv = document.createElement('div');
    msgDiv.className = `message ${role}`;

    const bubble = document.createElement('div');
    bubble.className = 'message-bubble';
    bubble.innerHTML = renderMarkdown(content);

    const time = document.createElement('div');
    time.className = 'message-time';
    time.textContent = formatTime(timestamp);

    msgDiv.appendChild(bubble);
    msgDiv.appendChild(time);
    el.messages.appendChild(msgDiv);
    el.messages.scrollTop = el.messages.scrollHeight;

    return msgDiv;
}

function addAssistantMessagePlaceholder() {
    const msgDiv = document.createElement('div');
    msgDiv.className = 'message assistant';

    const bubble = document.createElement('div');
    bubble.className = 'message-bubble';
    bubble.innerHTML = '<span class="typing-indicator"><span></span><span></span><span></span></span>';

    const time = document.createElement('div');
    time.className = 'message-time';
    time.textContent = formatTime(Math.floor(Date.now() / 1000));

    msgDiv.appendChild(bubble);
    msgDiv.appendChild(time);
    el.messages.appendChild(msgDiv);
    el.messages.scrollTop = el.messages.scrollHeight;

    return bubble;
}

function appendStreamText(text) {
    if (!currentAssistantMessageEl) return;
    currentAssistantContent += text;
    currentAssistantMessageEl.innerHTML = renderMarkdown(currentAssistantContent);
    el.messages.scrollTop = el.messages.scrollHeight;
}

async function sendMessage() {
    if (isStreaming) {
        showToast('请等待当前响应完成');
        return;
    }

    const message = el.messageInput.value.trim();
    if (!message) {
        showToast('请输入消息内容');
        return;
    }

    // 关键检查：必须有模型
    if (!currentModel && !selectedModel) {
        showToast('请先选择模型并创建会话');
        return;
    }

    if (!currentSessionId) {
        showToast('请先创建或选择一个会话');
        return;
    }

    isStreaming = true;
    el.sendBtn.disabled = true;
    el.sendBtn.textContent = '发送中...';

    // 添加用户消息
    appendMessage('user', message, Math.floor(Date.now() / 1000));
    el.messageInput.value = '';
    el.charCount.textContent = '0/2000';

    // 添加助手消息占位
    currentAssistantContent = '';
    currentAssistantMessageEl = addAssistantMessagePlaceholder();

    try {
        await sendMessageStream(currentSessionId, message);
    } catch (e) {
        if (currentAssistantMessageEl) {
            currentAssistantMessageEl.innerHTML = `<span style="color:#e74c3c;">${escapeHtml(e.message || '消息发送失败')}</span>`;
        }
        showToast(e.message || '消息发送失败，请检查网络连接');
    } finally {
        isStreaming = false;
        currentAssistantMessageEl = null;
        currentAssistantContent = '';
        el.sendBtn.disabled = false;
        el.sendBtn.textContent = '发送';
        // 刷新会话列表以更新时间
        renderSessionList();
    }
}

// ========== 事件绑定 ==========

function bindEvents() {
    el.newChatBtn.addEventListener('click', openModelModal);
    el.welcomeNewChatBtn.addEventListener('click', openModelModal);
    el.cancelModelBtn.addEventListener('click', closeModelModal);
    el.confirmModelBtn.addEventListener('click', confirmCreateSession);

    // 小菜单：点击"删除对话"执行删除
    el.sessionMenuDelete.addEventListener('click', async (e) => {
        e.stopPropagation();
        const id = menuSessionId;
        hideSessionMenu();
        if (!id) return;
        try {
            await deleteSession(id);
            showToast('会话已删除');
            if (currentSessionId === id) {
                currentSessionId = null;
                currentModel = null;
                selectedModel = null;
                showWelcome();
            }
            renderSessionList();
        } catch {}
    });

    // 点击空白处 / 按Esc / 滚动 / 窗口缩放时关闭小菜单
    document.addEventListener('click', hideSessionMenu);
    document.addEventListener('keydown', (e) => {
        if (e.key === 'Escape') hideSessionMenu();
    });
    el.sessionList.addEventListener('scroll', hideSessionMenu);
    window.addEventListener('resize', hideSessionMenu);

    // 点击遮罩关闭弹窗
    el.modelModal.addEventListener('click', (e) => {
        if (e.target === el.modelModal) closeModelModal();
    });

    el.sendBtn.addEventListener('click', sendMessage);

    el.messageInput.addEventListener('input', () => {
        const len = el.messageInput.value.length;
        el.charCount.textContent = `${len}/2000`;
        // 自适应高度
        el.messageInput.style.height = 'auto';
        el.messageInput.style.height = Math.min(el.messageInput.scrollHeight, 150) + 'px';
    });

    el.messageInput.addEventListener('keydown', (e) => {
        if (e.key === 'Enter' && !e.shiftKey) {
            e.preventDefault();
            sendMessage();
        }
    });
}

// ========== 初始化 ==========

async function init() {
    bindEvents();
    showWelcome();
    await renderSessionList();
}

init();
