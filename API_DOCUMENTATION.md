# ChatServer API 接口文档

## 概述

本文档描述了ChatServer提供的所有RESTful API接口。所有接口都使用JSON格式进行数据交换，支持CORS跨域访问。

## 基础信息

- **Base URL**: `http://localhost:8080`
- **Content-Type**: `application/json`
- **字符编码**: UTF-8
- **认证方式**: 暂无（生产环境建议添加）

## 通用响应格式

### 成功响应

```json
{
  "success": true,
  "message": "操作成功",
  "data": {
    // 具体数据
  }
}
```

### 失败响应

```json
{
  "success": false,
  "message": "错误描述信息"
}
```

## HTTP状态码

| 状态码 | 说明 |
|-------|------|
| 200 | 请求成功 |
| 400 | 请求参数错误 |
| 404 | 资源不存在 |
| 500 | 服务器内部错误 |

## API接口列表

### 1. 获取模型列表

获取服务器支持的所有AI模型信息。

**接口地址**: `GET /api/models`

**请求参数**: 无

**响应示例**:
```json
{
  "success": true,
  "message": "获取模型列表成功",
  "data": {
    "models": [
      {
        "modelName": "deepseek-chat",
        "modelDescription": "DeepSeek聊天模型",
        "provider": "DeepSeek",
        "endpoint": "https://api.deepseek.com",
        "isAvailable": true
      },
      {
        "modelName": "doubao",
        "modelDescription": "豆包聊天模型",
        "provider": "字节跳动",
        "endpoint": "https://ark.cn-beijing.volces.com",
        "isAvailable": true
      },
      {
        "modelName": "qwen",
        "modelDescription": "通义千问模型",
        "provider": "阿里云",
        "endpoint": "https://dashscope.aliyuncs.com",
        "isAvailable": true
      },
      {
        "modelName": "kimi",
        "modelDescription": "Kimi聊天模型",
        "provider": "Moonshot AI",
        "endpoint": "https://api.moonshot.cn",
        "isAvailable": true
      },
      {
        "modelName": "deepseek-r1:7b",
        "modelDescription": "本地DeepSeek模型",
        "provider": "Ollama",
        "endpoint": "http://127.0.0.1:11434",
        "isAvailable": true
      }
    ]
  }
}
```

**cURL示例**:
```bash
curl -X GET http://localhost:8080/api/models
```

**JavaScript示例**:
```javascript
fetch('http://localhost:8080/api/models')
  .then(response => response.json())
  .then(data => {
    if (data.success) {
      console.log('可用模型:', data.data.models);
    }
  });
```

---

### 2. 创建会话

创建一个新的聊天会话。

**接口地址**: `POST /api/session`

**请求参数**:

| 参数名 | 类型 | 必填 | 说明 |
|-------|------|------|------|
| modelName | string | 是 | 要使用的模型名称 |

**请求示例**:
```json
{
  "modelName": "deepseek-chat"
}
```

**响应示例**:
```json
{
  "success": true,
  "message": "会话创建成功",
  "data": {
    "sessionId": "session_1713648000000_1"
  }
}
```

**错误响应**:
```json
{
  "success": false,
  "message": "模型不存在或不可用"
}
```

**cURL示例**:
```bash
curl -X POST http://localhost:8080/api/session \
  -H "Content-Type: application/json" \
  -d '{
    "modelName": "deepseek-chat"
  }'
```

**JavaScript示例**:
```javascript
fetch('http://localhost:8080/api/session', {
  method: 'POST',
  headers: {
    'Content-Type': 'application/json'
  },
  body: JSON.stringify({
    modelName: 'deepseek-chat'
  })
})
  .then(response => response.json())
  .then(data => {
    if (data.success) {
      console.log('会话ID:', data.data.sessionId);
    }
  });
```

---

### 3. 获取会话列表

获取所有存在的会话列表。

**接口地址**: `GET /api/sessions`

**请求参数**: 无

**响应示例**:
```json
{
  "success": true,
  "message": "获取会话列表成功",
  "data": {
    "sessions": [
      {
        "sessionId": "session_1713648000000_1",
        "modelName": "deepseek-chat",
        "createTime": 1713648000,
        "lastUpdateTime": 1713648100
      },
      {
        "sessionId": "session_1713648200000_2",
        "modelName": "doubao",
        "createTime": 1713648200,
        "lastUpdateTime": 1713648300
      }
    ]
  }
}
```

**cURL示例**:
```bash
curl -X GET http://localhost:8080/api/sessions
```

**JavaScript示例**:
```javascript
fetch('http://localhost:8080/api/sessions')
  .then(response => response.json())
  .then(data => {
    if (data.success) {
      console.log('会话列表:', data.data.sessions);
    }
  });
```

---

### 4. 删除会话

删除指定的会话及其所有消息历史。

**接口地址**: `DELETE /api/session/{id}`

**URL参数**:

| 参数名 | 类型 | 必填 | 说明 |
|-------|------|------|------|
| id | string | 是 | 会话ID |

**响应示例**:
```json
{
  "success": true,
  "message": "会话删除成功"
}
```

**错误响应**:
```json
{
  "success": false,
  "message": "会话不存在"
}
```

**cURL示例**:
```bash
curl -X DELETE http://localhost:8080/api/session/session_1713648000000_1
```

**JavaScript示例**:
```javascript
const sessionId = 'session_1713648000000_1';
fetch(`http://localhost:8080/api/session/${sessionId}`, {
  method: 'DELETE'
})
  .then(response => response.json())
  .then(data => {
    if (data.success) {
      console.log('会话删除成功');
    }
  });
```

---

### 5. 获取会话历史

获取指定会话的所有消息历史。

**接口地址**: `GET /api/session/{id}/history`

**URL参数**:

| 参数名 | 类型 | 必填 | 说明 |
|-------|------|------|------|
| id | string | 是 | 会话ID |

**响应示例**:
```json
{
  "success": true,
  "message": "获取会话历史成功",
  "data": {
    "sessionId": "session_1713648000000_1",
    "messages": [
      {
        "messageId": "msg_1",
        "role": "user",
        "contents": [
          {
            "type": "input_text",
            "text": "你好，请介绍一下C++"
          }
        ],
        "timeStamp": 1713648000
      },
      {
        "messageId": "msg_2",
        "role": "assistant",
        "contents": [
          {
            "type": "input_text",
            "text": "C++是一种通用的编程语言..."
          }
        ],
        "timeStamp": 1713648010
      }
    ]
  }
}
```

**错误响应**:
```json
{
  "success": false,
  "message": "会话不存在"
}
```

**cURL示例**:
```bash
curl -X GET http://localhost:8080/api/session/session_1713648000000_1/history
```

**JavaScript示例**:
```javascript
const sessionId = 'session_1713648000000_1';
fetch(`http://localhost:8080/api/session/${sessionId}/history`)
  .then(response => response.json())
  .then(data => {
    if (data.success) {
      console.log('消息历史:', data.data.messages);
    }
  });
```

---

### 6. 发送消息（非流式）

向指定会话发送消息，等待完整响应后返回。

**接口地址**: `POST /api/message`

**请求参数**:

| 参数名 | 类型 | 必填 | 说明 |
|-------|------|------|------|
| sessionId | string | 是 | 会话ID |
| message | object | 是 | 消息对象 |
| message.role | string | 是 | 消息角色（user/assistant/system） |
| message.contents | array | 是 | 内容列表 |
| message.contents[].type | string | 是 | 内容类型（input_text/input_image） |
| message.contents[].text | string | 否 | 文本内容（type=input_text时必填） |
| message.contents[].image_url | string | 否 | 图片URL（type=input_image时必填） |

**请求示例（纯文本）**:
```json
{
  "sessionId": "session_1713648000000_1",
  "message": {
    "role": "user",
    "contents": [
      {
        "type": "input_text",
        "text": "你好，请介绍一下C++编程语言"
      }
    ]
  }
}
```

**请求示例（多模态）**:
```json
{
  "sessionId": "session_1713648000000_1",
  "message": {
    "role": "user",
    "contents": [
      {
        "type": "input_text",
        "text": "请描述这张图片"
      },
      {
        "type": "input_image",
        "image_url": "https://example.com/image.jpg"
      }
    ]
  }
}
```

**响应示例**:
```json
{
  "success": true,
  "message": "消息发送成功",
  "data": {
    "response": "C++是一种通用的编程语言，由Bjarne Stroustrup于1979年在贝尔实验室开始开发..."
  }
}
```

**错误响应**:
```json
{
  "success": false,
  "message": "会话不存在"
}
```

**cURL示例**:
```bash
curl -X POST http://localhost:8080/api/message \
  -H "Content-Type: application/json" \
  -d '{
    "sessionId": "session_1713648000000_1",
    "message": {
      "role": "user",
      "contents": [
        {
          "type": "input_text",
          "text": "你好，请介绍一下C++"
        }
      ]
    }
  }'
```

**JavaScript示例**:
```javascript
fetch('http://localhost:8080/api/message', {
  method: 'POST',
  headers: {
    'Content-Type': 'application/json'
  },
  body: JSON.stringify({
    sessionId: 'session_1713648000000_1',
    message: {
      role: 'user',
      contents: [
        {
          type: 'input_text',
          text: '你好，请介绍一下C++'
        }
      ]
    }
  })
})
  .then(response => response.json())
  .then(data => {
    if (data.success) {
      console.log('AI回复:', data.data.response);
    }
  });
```

---

### 7. 发送消息（流式）

向指定会话发送消息，以流式方式返回响应。

**接口地址**: `POST /api/message/stream`

**请求参数**: 同非流式接口

**请求示例**:
```json
{
  "sessionId": "session_1713648000000_1",
  "message": {
    "role": "user",
    "contents": [
      {
        "type": "input_text",
        "text": "请用3句话介绍一下面向对象编程"
      }
    ]
  }
}
```

**响应格式**: Server-Sent Events (SSE)

每个数据块格式：
```
data: {"chunk": "文本片段", "isDone": false}
```

完整响应示例：
```
data: {"chunk": "面向对象编程", "isDone": false}

data: {"chunk": "是一种编程范式", "isDone": false}

data: {"chunk": "它使用对象和类来设计软件", "isDone": false}

data: {"chunk": "通过封装、继承和多态提高代码复用性", "isDone": true}
```

**cURL示例**:
```bash
curl -X POST http://localhost:8080/api/message/stream \
  -H "Content-Type: application/json" \
  -d '{
    "sessionId": "session_1713648000000_1",
    "message": {
      "role": "user",
      "contents": [
        {
          "type": "input_text",
          "text": "请用3句话介绍一下面向对象编程"
        }
      ]
    }
  }'
```

**JavaScript示例**:
```javascript
fetch('http://localhost:8080/api/message/stream', {
  method: 'POST',
  headers: {
    'Content-Type': 'application/json'
  },
  body: JSON.stringify({
    sessionId: 'session_1713648000000_1',
    message: {
      role: 'user',
      contents: [
        {
          type: 'input_text',
          text: '请用3句话介绍一下面向对象编程'
        }
      ]
    }
  })
})
  .then(response => {
    const reader = response.body.getReader();
    const decoder = new TextDecoder();
    let fullResponse = '';

    function readStream() {
      return reader.read().then(({ done, value }) => {
        if (done) {
          console.log('完整响应:', fullResponse);
          return;
        }

        const chunk = decoder.decode(value);
        const lines = chunk.split('\n');

        for (const line of lines) {
          if (line.startsWith('data: ')) {
            const data = JSON.parse(line.slice(6));
            if (data.chunk) {
              fullResponse += data.chunk;
              console.log('收到片段:', data.chunk);
            }
            if (data.isDone) {
              console.log('流式响应结束');
            }
          }
        }

        return readStream();
      });
    }

    return readStream();
  });
```

**Python示例**:
```python
import requests
import json

def stream_message(session_id, message):
    url = 'http://localhost:8080/api/message/stream'
    headers = {'Content-Type': 'application/json'}
    data = {
        'sessionId': session_id,
        'message': {
            'role': 'user',
            'contents': [
                {
                    'type': 'input_text',
                    'text': message
                }
            ]
        }
    }

    response = requests.post(url, headers=headers, json=data, stream=True)
    
    full_response = ''
    for line in response.iter_lines():
        if line:
            line = line.decode('utf-8')
            if line.startswith('data: '):
                data = json.loads(line[6:])
                if data.get('chunk'):
                    full_response += data['chunk']
                    print(data['chunk'], end='', flush=True)
                if data.get('isDone'):
                    print('\n流式响应结束')
    
    return full_response

# 使用示例
session_id = 'session_1713648000000_1'
response = stream_message(session_id, '请用3句话介绍一下面向对象编程')
```

---

## 错误处理

### 错误码说明

| 错误信息 | 说明 | 解决方案 |
|---------|------|---------|
| 请求体解析失败 | JSON格式错误 | 检查请求体格式是否正确 |
| 缺少必要参数 | 缺少sessionId或message | 确保所有必填参数都已提供 |
| 会话不存在 | 指定的会话ID不存在 | 检查会话ID是否正确 |
| 模型不可用 | 指定的模型未初始化或不可用 | 检查模型配置是否正确 |
| SDK未初始化 | ChatSDK未正确初始化 | 检查服务器日志，确认SDK初始化成功 |
| 内部服务器错误 | 服务器内部错误 | 查看服务器日志获取详细错误信息 |

### 错误响应示例

```json
{
  "success": false,
  "message": "会话不存在"
}
```

---

## 完整使用示例

### 创建会话并发送消息

```javascript
// 1. 创建会话
async function createSession() {
  const response = await fetch('http://localhost:8080/api/session', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      modelName: 'deepseek-chat'
    })
  });
  
  const data = await response.json();
  if (data.success) {
    return data.data.sessionId;
  } else {
    throw new Error(data.message);
  }
}

// 2. 发送消息
async function sendMessage(sessionId, text) {
  const response = await fetch('http://localhost:8080/api/message', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      sessionId: sessionId,
      message: {
        role: 'user',
        contents: [
          {
            type: 'input_text',
            text: text
          }
        ]
      }
    })
  });
  
  const data = await response.json();
  if (data.success) {
    return data.data.response;
  } else {
    throw new Error(data.message);
  }
}

// 3. 流式发送消息
async function sendMessageStream(sessionId, text, onChunk) {
  const response = await fetch('http://localhost:8080/api/message/stream', {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json'
    },
    body: JSON.stringify({
      sessionId: sessionId,
      message: {
        role: 'user',
        contents: [
          {
            type: 'input_text',
            text: text
          }
        ]
      }
    })
  });

  const reader = response.body.getReader();
  const decoder = new TextDecoder();
  let fullResponse = '';

  while (true) {
    const { done, value } = await reader.read();
    if (done) break;

    const chunk = decoder.decode(value);
    const lines = chunk.split('\n');

    for (const line of lines) {
      if (line.startsWith('data: ')) {
        const data = JSON.parse(line.slice(6));
        if (data.chunk) {
          fullResponse += data.chunk;
          onChunk(data.chunk);
        }
      }
    }
  }

  return fullResponse;
}

// 完整使用流程
async function main() {
  try {
    // 创建会话
    const sessionId = await createSession();
    console.log('会话ID:', sessionId);

    // 非流式发送
    const response = await sendMessage(sessionId, '你好，请介绍一下C++');
    console.log('AI回复:', response);

    // 流式发送
    await sendMessageStream(sessionId, '请用3句话介绍一下面向对象编程', (chunk) => {
      console.log('收到片段:', chunk);
    });

  } catch (error) {
    console.error('错误:', error.message);
  }
}

main();
```

---

## 注意事项

1. **会话管理**: 会话ID需要在客户端保存，用于后续的消息发送
2. **消息历史**: 系统会自动维护会话的消息历史，无需手动管理
3. **流式响应**: 流式响应使用SSE格式，客户端需要正确解析
4. **错误处理**: 所有请求都可能失败，建议添加适当的错误处理
5. **CORS**: 服务器支持CORS，允许跨域访问
6. **并发限制**: 建议控制并发请求数量，避免服务器过载

---

## 性能优化建议

1. **连接复用**: 使用HTTP Keep-Alive复用连接
2. **批量操作**: 对于多个消息，考虑批量发送
3. **缓存**: 缓存模型列表等不常变化的数据
4. **超时设置**: 设置合理的请求超时时间
5. **重试机制**: 对于网络错误，实现重试机制

---

## 版本历史

| 版本 | 日期 | 说明 |
|-----|------|------|
| 1.0.0 | 2024-04-16 | 初始版本 |

---

## 联系方式

如有问题或建议，请联系项目维护者。