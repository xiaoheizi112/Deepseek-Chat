#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>          // Qt基础窗口类
#include <QNetworkAccessManager>  // 网络请求管理器

QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

/**
 * @brief 主窗口类 - DeepSeek AI聊天应用
 * 
 * 实现与DeepSeek API的聊天交互功能，支持：
 * - 文本输入和显示
 * - 回车键快捷发送
 * - 流式响应处理
 */
class Widget : public QWidget
{
    Q_OBJECT

public:
    // 构造函数和析构函数
    Widget(QWidget *parent = nullptr);
    ~Widget();

protected:
    // 事件过滤器（用于InputEdit的回车键处理）
    bool eventFilter(QObject *obj, QEvent *event) override;

private slots:
    // 发送按钮点击事件处理
    void on_pushButton_clicked();
    
    // 清空对话按钮点击事件处理
    void on_clearButton_clicked();

private:
    Ui::Widget *ui;                    // UI界面指针
    QNetworkAccessManager *manager;    // 网络请求管理器
    QList<QJsonObject> conversationHistory;  // 对话历史存储
    QString currentAssistantMessage;   // 当前AI回复消息（用于流式接收）
    
    // 私有方法
    void addMessageToHistory(const QString &role, const QString &content);
    void clearConversationHistory();
};
#endif // WIDGET_H
