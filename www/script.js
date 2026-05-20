(function() {
    // ---------- 状态 ----------
    let currentSessionId = null;
    let currentModelName = null;
    let selectedModel = null;
    const baseUrl = "";
    let selectedImages = [];

    // DOM 缓存
    const els = {
        emptyState: document.getElementById("emptyState"),
        chatContainer: document.getElementById("chatContainer"),
        inputArea: document.getElementById("inputArea"),
        sessionList: document.getElementById("sessionList"),
        msgInput: document.getElementById("msgInput"),
        wordCount: document.getElementById("wordCount"),
        newChatBtn: document.getElementById("newChatBtn"),
        emptyNewChat: document.getElementById("emptyNewChat"),
        modelModal: document.getElementById("modelModal"),
        modelList: document.getElementById("modelList"),
        closeModal: document.getElementById("closeModal"),
        cancelCreate: document.getElementById("cancelCreate"),
        confirmCreate: document.getElementById("confirmCreate"),
        sendBtn: document.getElementById("sendBtn"),
        imageInput: document.getElementById("imageInput"),
        uploadImageBtn: document.getElementById("uploadImageBtn"),
        imagePreviewContainer: document.getElementById("imagePreviewContainer")
    };

    // ---------- 工具 ----------
    const formatTime = ts => new Date(ts * 1000).toLocaleString("zh-CN");
    const scrollToBottom = () => els.chatContainer.scrollTop = els.chatContainer.scrollHeight;
    function showToast(msg) {
        const toast = document.createElement('div');
        toast.className = 'toast';
        toast.innerHTML = `<i class="fas fa-info-circle"></i> ${msg}`;
        document.body.appendChild(toast);
        setTimeout(() => toast.remove(), 3000);
    }

    // 图片压缩
    function compressImage(file) {
        return new Promise((resolve, reject) => {
            const reader = new FileReader();
            reader.onload = (e) => {
                const img = new Image();
                img.onload = () => {
                    const maxW = 1024;
                    let w = img.width, h = img.height;
                    if (w > maxW) { h = h * maxW / w; w = maxW; }
                    const canvas = document.createElement('canvas');
                    canvas.width = w; canvas.height = h;
                    canvas.getContext('2d').drawImage(img, 0, 0, w, h);
                    resolve(canvas.toDataURL(file.type || 'image/jpeg', 0.7));
                };
                img.onerror = reject;
                img.src = e.target.result;
            };
            reader.readAsDataURL(file);
        });
    }

    function renderImagePreviews() {
        els.imagePreviewContainer.innerHTML = '';
        selectedImages.forEach((url, idx) => {
            const div = document.createElement('div');
            div.className = 'image-preview';
            div.innerHTML = `<img src="${url}" alt=""><span class="remove-img" data-idx="${idx}">&times;</span>`;
            els.imagePreviewContainer.appendChild(div);
        });
        document.querySelectorAll('.remove-img').forEach(btn => {
            btn.onclick = (e) => {
                const idx = parseInt(e.target.dataset.idx);
                selectedImages.splice(idx, 1);
                renderImagePreviews();
            };
        });
    }

    // API 封装
    async function apiRequest(url, options = {}) {
        return fetch(`${baseUrl}${url}`, {
            ...options,
            headers: { "Content-Type": "application/json", ...options.headers }
        });
    }
    const getModels = async () => { const r = await apiRequest("/api/models"); const d = await r.json(); return d.success ? d.data : []; };
    const createSession = async (model) => { const r = await apiRequest("/api/session", { method:"POST", body: JSON.stringify({model}) }); const d = await r.json(); return d.success ? d.data : null; };
    const getSessions = async () => { const r = await apiRequest("/api/sessions"); const d = await r.json(); return d.success ? d.data : []; };
    const getHistory = async (id) => { const r = await apiRequest(`/api/session/${id}/history`); const d = await r.json(); return d.success ? d.data : []; };
    const delSession = async (id) => { await apiRequest(`/api/session/${id}`, { method:"DELETE" }); };

    // 消息渲染
    function appendMessage(role, content, images = []) {
        const div = document.createElement('div');
        div.className = `chat-bubble bubble-${role}`;
        if (role === 'user') {
            let html = '';
            if (content) html += `<p>${content}</p>`;
            images.forEach(url => {
                html += `<img class="msg-image" src="${url}" loading="lazy" onclick="window.openLightbox('${url}')">`;
            });
            div.innerHTML = html;
        } else {
            div.innerHTML = marked.parse(content || '');
        }
        els.chatContainer.appendChild(div);
        scrollToBottom();
        div.querySelectorAll('pre code').forEach(block => hljs.highlightElement(block));
        return div;
    }
    function updateMessageContent(div, text) {
        div.innerHTML = marked.parse(text);
        div.querySelectorAll('pre code').forEach(block => hljs.highlightElement(block));
        scrollToBottom();
    }
    window.openLightbox = (url) => {
        const lb = document.createElement('div');
        lb.style.cssText = 'position:fixed;inset:0;background:rgba(0,0,0,0.9);display:flex;align-items:center;justify-content:center;z-index:9999;';
        lb.innerHTML = `<img src="${url}" style="max-width:90vw;max-height:90vh;border-radius:12px;" onclick="this.parentElement.remove()">`;
        document.body.appendChild(lb);
    };

    // 发送消息
    async function handleSendMessage() {
        const text = els.msgInput.value.trim();
        if (!text && selectedImages.length === 0) return;
        if (!currentSessionId) return;

        if (selectedImages.length > 0 && currentModelName !== 'doubao') {
            showToast('该模型暂不支持图片，请使用豆包模型');
            return;
        }

        els.msgInput.value = '';
        els.wordCount.textContent = "0/2000";
        els.sendBtn.disabled = true;

        appendMessage('user', text, selectedImages);
        const aiDiv = appendMessage('ai', '思考中...');

        const payload = { session_id: currentSessionId };
        if (selectedImages.length > 0) {
            payload.message = { text, images: selectedImages };
        } else {
            payload.message = text;
        }

        const imagesToSend = [...selectedImages];
        selectedImages = [];
        renderImagePreviews();

        try {
            const res = await fetch(`${baseUrl}/api/message/async`, {
                method: 'POST',
                headers: { 'Content-Type': 'application/json' },
                body: JSON.stringify(payload)
            });
            if (!res.ok) throw new Error('请求失败');
            const reader = res.body.getReader();
            const decoder = new TextDecoder('utf-8');
            let aiText = '';
            while (true) {
                const { done, value } = await reader.read();
                if (done) break;
                const chunk = decoder.decode(value, { stream: true });
                chunk.split('\n\n').forEach(line => {
                    if (line.startsWith('data: ')) {
                        const data = line.substring(6);
                        if (data === '[DONE]') return;
                        aiText += data;
                        updateMessageContent(aiDiv, aiText);
                    }
                });
            }
        } catch (err) {
            updateMessageContent(aiDiv, '❌ 服务异常，请重试');
        } finally {
            els.sendBtn.disabled = false;
            renderSessions();
        }
    }

    // 会话列表渲染
    async function renderSessions() {
        const list = await getSessions();
        els.sessionList.innerHTML = "";
        list.forEach(item => {
            const div = document.createElement("div");
            div.className = "session-item";
            div.dataset.id = item.id;
            if (item.id === currentSessionId) div.classList.add("active");
            div.innerHTML = `
                <div class="session-model"><i class="fas fa-robot"></i> ${item.model}</div>
                <div class="session-preview">${item.first_user_message || "新对话"}</div>
                <div class="session-time">${formatTime(item.updated_at)}</div>
                <i class="fa-solid fa-trash-can delete-btn"></i>
            `;
            div.addEventListener("click", e => {
                if (!e.target.closest(".delete-btn")) openSession(item.id);
            });
           div.querySelector(".delete-btn").addEventListener("click", async e => {
                e.stopPropagation();
                e.preventDefault();
                if (!confirm("确定删除此会话？")) return;
                try {
                    await delSession(item.id);
                    if (currentSessionId === item.id) {
                        resetChat();
                    }
                    await renderSessions();
                } catch (err) {
                    console.error('删除会话失败:', err);
                    showToast('删除失败，请重试');
                }
            });
            els.sessionList.appendChild(div);
        });
    }

    async function renderModels() {
        const models = await getModels();
        els.modelList.innerHTML = "";
        selectedModel = null;
        models.forEach(model => {
            const div = document.createElement("div");
            div.className = "model-item";
            div.innerHTML = `<div class="model-name"><i class="fas fa-microchip"></i> ${model.name}</div><div class="model-desc">${model.desc || '强大的语言模型'}</div>`;
            div.addEventListener("click", () => {
                document.querySelectorAll(".model-item").forEach(el => el.classList.remove("selected"));
                div.classList.add("selected");
                selectedModel = model.name;
            });
            els.modelList.appendChild(div);
        });
    }

    async function openSession(id) {
        currentSessionId = id;
        els.emptyState.classList.add("hidden");
        els.chatContainer.classList.remove("hidden");
        els.inputArea.classList.remove("hidden");
        document.querySelectorAll(".session-item").forEach(el => {
            el.classList.remove("active");
            if (el.dataset.id === id) el.classList.add("active");
        });
        const msgs = await getHistory(id);
        const sessions = await getSessions();
        const session = sessions.find(s => s.id === id);
        if (session) currentModelName = session.model;
        els.chatContainer.innerHTML = "";
        msgs.forEach(m => {
            let text = '';
            let images = [];
            if (m.contents && Array.isArray(m.contents)) {
                m.contents.forEach(item => {
                    if (item.type === 'input_text') text += item.text;
                    else if (item.type === 'input_image') images.push(item.image_url);
                });
            } else {
                text = m.content || '';
            }
            appendMessage(m.role, text, images);
        });
        scrollToBottom();
    }

    function resetChat() {
        currentSessionId = null;
        currentModelName = null;
        selectedImages = [];
        renderImagePreviews();
        els.emptyState.classList.remove("hidden");
        els.chatContainer.classList.add("hidden");
        els.inputArea.classList.add("hidden");
    }

    // 打开模型弹窗
    async function openModelModal() {
        await renderModels();
        els.modelModal.classList.remove("hidden");
    }

    // 事件绑定
    els.newChatBtn.addEventListener('click', openModelModal);
    els.emptyNewChat.addEventListener('click', openModelModal);
    els.closeModal.addEventListener('click', () => els.modelModal.classList.add("hidden"));
    els.cancelCreate.addEventListener('click', () => els.modelModal.classList.add("hidden"));
    els.confirmCreate.addEventListener('click', async () => {
        if (!selectedModel) {
            showToast('请先选择一个模型');
            return;
        }
        const session = await createSession(selectedModel);
        if (!session) {
            showToast('创建会话失败');
            return;
        }
        els.modelModal.classList.add("hidden");
        await renderSessions();
        await openSession(session.session_id);
    });

    els.uploadImageBtn.addEventListener('click', () => els.imageInput.click());
    els.imageInput.addEventListener('change', async (e) => {
        const files = Array.from(e.target.files);
        if (files.length + selectedImages.length > 4) {
            showToast('最多上传4张图片');
            return;
        }
        for (const file of files) {
            if (file.size > 10 * 1024 * 1024) {
                showToast('图片不能超过10MB');
                continue;
            }
            try {
                const compressed = await compressImage(file);
                selectedImages.push(compressed);
            } catch (err) {
                showToast('图片处理失败');
            }
        }
        renderImagePreviews();
        e.target.value = '';
    });

    els.sendBtn.addEventListener('click', handleSendMessage);
    els.msgInput.addEventListener('keydown', e => {
        if (e.key === 'Enter' && !e.shiftKey) {
            e.preventDefault();
            handleSendMessage();
        }
    });
    els.msgInput.addEventListener('input', () => {
        els.wordCount.textContent = `${els.msgInput.value.length}/2000`;
    });

    // 初始化
    window.addEventListener('load', () => {
        renderSessions();
    });
})();
