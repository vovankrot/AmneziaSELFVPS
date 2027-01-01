#pragma once
#include <QAbstractListModel>
#include <QJsonObject>
class MieruConfigModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles { PortRole, TransportRole };
    explicit MieruConfigModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex & = {}) const override { return 1; }
    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
public slots:
    void updateModel(const QJsonObject &config);
    QJsonObject getConfig() const;
    bool portChanged() const;
protected:
    QHash<int,QByteArray> roleNames() const override;
private:
    QJsonObject m_fullConfig, m_protocolConfig;
};
