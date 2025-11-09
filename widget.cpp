#include "widget.h"
#include "ui_widget.h"
#include <QNetworkRequest>    // 网络请求类
#include <QUrl>               // URL处理类
#include <QJsonArray>         // JSON数组处理
#include <QJsonObject>        // JSON对象处理
#include <QJsonDocument>      // JSON文档处理
#include <QNetworkReply>      // 网络响应类
#include <QDebug>             // 调试输出
#include <QSslSocket>         // SSL套接字
#include <QJsonParseError>    // JSON解析错误处理
#include <QKeyEvent>          // 键盘事件处理

/**
 * @brief 构造函数 - 初始化主窗口
 * 
 * 功能包括：
 * - 初始化UI界面
 * - 创建网络管理器
 * - 设置输入框焦点策略
 * - 安装事件过滤器
 * - 检查SSL支持状态
 */
Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    // 初始化UI界面
    ui->setupUi(this);

    // 创建网络请求管理器
    manager = new QNetworkAccessManager;

    // 设置InputEdit的焦点策略，确保能接收键盘事件
    ui->InputEdit->setFocusPolicy(Qt::StrongFocus);
    
    // 程序启动时给InputEdit设置焦点，提升用户体验
    ui->InputEdit->setFocus();
    
    // 为InputEdit安装事件过滤器，用于处理回车键发送功能
    ui->InputEdit->installEventFilter(this);

    // 输出SSL支持信息，用于调试网络连接问题
    qDebug() << "SSL support:" << QSslSocket::supportsSsl();
    qDebug() << "SSL version:" << QSslSocket::sslLibraryVersionString();

    // 初始化对话历史，添加系统消息
    QJsonObject systemMsg;
    systemMsg["role"] = "system";
    systemMsg["content"] = "You are a helpful assistant";
    conversationHistory.append(systemMsg);
}

/**
 * @brief 析构函数 - 清理资源
 * 
 * 释放UI界面指针，Qt会自动处理其他资源
 */
Widget::~Widget()
{
    delete ui;
}

/**
 * @brief 发送按钮点击事件处理函数
 * 
 * 完整的消息发送流程：
 * 1. 获取用户输入文本
 * 2. 清空输入框并在输出区显示用户消息
 * 3. 构建DeepSeek API请求
 * 4. 发送HTTP POST请求
 * 5. 处理流式响应数据
 * 6. 实时显示AI回复内容
 */
void Widget::on_pushButton_clicked()
{
    // 1. 获取用户输入的文本内容
    QString text = ui->InputEdit->toPlainText();

    // 2. 清空输入框，准备下次输入
    ui->InputEdit->clear();
    
    // 3. 在输出区域显示用户消息
    ui->OutEdit->insertPlainText("-->");
    ui->OutEdit->insertPlainText(text);
    ui->OutEdit->insertPlainText("\n\n");

    // 4. 将用户消息添加到对话历史
    addMessageToHistory("user", text);

    // 5. 构建HTTP请求头
    QNetworkRequest request;
    request.setUrl(QUrl("https://api.deepseek.com/chat/completions"));
    request.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    request.setRawHeader("Accept","application/json");
    request.setRawHeader("Authorization","Bearer sk-a63ea062745f4e3cbf5961d4ba2fbb57");

    // 6. 构建消息数组（使用完整的对话历史）
    QJsonArray messages;
    for(const QJsonObject &msg : conversationHistory) {
        messages.append(msg);
    }

    // 7. 构建完整的请求体
    QJsonObject requestBody;
    requestBody["messages"] = messages;
    requestBody["model"] = "deepseek-chat";        // 使用的模型
    requestBody["max_tokens"] = 4096;              // 最大回复长度
    requestBody["stream"] = true;                  // 启用流式响应
    requestBody["temperature"] = 1;                // 回复的随机性

    // 8. 初始化当前AI回复消息
    currentAssistantMessage.clear();

    // 9. 发送POST请求到DeepSeek API
    QNetworkReply *reply = manager->post(request,QJsonDocument(requestBody).toJson());

    // 10. 处理流式响应数据
    connect(reply,&QNetworkReply::readyRead,this,[=]{
        // 逐行读取响应数据
        while(reply->canReadLine()){
            QString line = reply->readLine().trimmed();

            // 处理Server-Sent Events格式的数据
            if(line.startsWith("data: ")){
                line.remove(0,6);  // 移除"data: "前缀

                // 解析JSON响应
                QJsonParseError error;
                QJsonDocument doc = QJsonDocument::fromJson(line.toUtf8(),&error);
                if(error.error == QJsonParseError::NoError){
                    // 提取AI回复的内容片段
                    QString content = doc.object()["choices"].toArray().first()
                                          .toObject()["delta"].toObject()["content"].toString();
                    if(!content.isEmpty()){
                        // 累积AI回复内容
                        currentAssistantMessage += content;
                        
                        // 将光标移到文本末尾并插入新内容
                        ui->OutEdit->moveCursor(QTextCursor::End);
                        ui->OutEdit->insertPlainText(content);
                    }
                }
            }
        }
    });
    
    // 11. 请求完成后的清理工作
    connect(reply,&QNetworkReply::finished,this,[=]{
        // 将完整的AI回复添加到对话历史
        if(!currentAssistantMessage.isEmpty()) {
            addMessageToHistory("assistant", currentAssistantMessage);
        }
        
        // 在输出区域添加分隔符
        ui->OutEdit->moveCursor(QTextCursor::End);
        ui->OutEdit->insertPlainText("\n\n\n\n");

        // 释放网络回复对象
        reply->deleteLater();
    });
}



/**
 * @brief 事件过滤器 - 专门处理InputEdit的键盘事件
 * 
 * 功能说明：
 * - 拦截InputEdit控件的键盘事件
 * - 实现回车键快捷发送功能
 * - 支持Shift+回车键换行功能
 * 
 * @param obj 事件源对象
 * @param event 事件对象
 * @return true表示事件已处理，阻止继续传播；false表示事件继续传播
 */
bool Widget::eventFilter(QObject *obj, QEvent *event)
{
    // 只处理InputEdit的键盘按下事件
    if (obj == ui->InputEdit && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
        
        // 检测回车键（包括主键盘和数字键盘的回车键）
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
            // 检查是否同时按下了Shift键
            if (keyEvent->modifiers() & Qt::ShiftModifier) {
                // Shift+回车：允许换行，事件继续传播
                return false;
            } else {
                // 单独回车：触发发送功能，阻止事件传播（避免插入换行）
                on_pushButton_clicked();
                return true;
            }
        }
    }
    
    // 其他事件交给父类的事件过滤器处理
    return QWidget::eventFilter(obj, event);
}

/**
 * @brief 添加消息到对话历史
 * 
 * @param role 消息角色（"user", "assistant", "system"）
 * @param content 消息内容
 */
void Widget::addMessageToHistory(const QString &role, const QString &content)
{
    QJsonObject message;
    message["role"] = role;
    message["content"] = content;
    conversationHistory.append(message);
    
    // 可选：限制对话历史长度，保留最近的消息
    // 保留系统消息（第一条）+ 最近的20条对话
    if(conversationHistory.size() > 21) {
        // 保留第一条系统消息和最后20条消息
        QJsonObject systemMsg = conversationHistory.first();
        QList<QJsonObject> recentMessages = conversationHistory.mid(conversationHistory.size() - 20);
        conversationHistory.clear();
        conversationHistory.append(systemMsg);
        conversationHistory.append(recentMessages);
    }
}

/**
 * @brief 清空对话历史
 * 
 * 保留系统消息，清除所有用户和助手的对话记录
 */
void Widget::clearConversationHistory()
{
    // 保存系统消息
    QJsonObject systemMsg;
    if(!conversationHistory.isEmpty() && conversationHistory.first()["role"].toString() == "system") {
        systemMsg = conversationHistory.first();
    } else {
        // 如果没有系统消息，创建默认的
        systemMsg["role"] = "system";
        systemMsg["content"] = "You are a helpful assistant";
    }
    
    // 清空历史并重新添加系统消息
    conversationHistory.clear();
    conversationHistory.append(systemMsg);
    
    // 清空输出区域
    ui->OutEdit->clear();
}

/**
 * @brief 清空对话按钮点击事件处理函数
 * 
 * 清空对话历史和输出区域，重新开始对话
 */
void Widget::on_clearButton_clicked()
{
    clearConversationHistory();
}


