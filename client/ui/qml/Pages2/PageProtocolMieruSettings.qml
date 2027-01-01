import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import SortFilterProxyModel 0.2

import PageEnum 1.0
import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Config"
import "../Components"

PageType {
    id: root

    BackButtonType {
        id: backButton

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 20 + SettingsController.safeAreaTopMargin

        onFocusChanged: {
            if (this.activeFocus) {
                listView.positionViewAtBeginning()
            }
        }
    }

    ListViewType {
        id: listView

        anchors.top: backButton.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right

        enabled: ServersModel.isProcessedServerHasWriteAccess()
        model: MieruConfigModel

        delegate: ColumnLayout {
            width: listView.width

            spacing: 0

            BaseHeaderType {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                headerText: qsTr("Настройки Mieru")
            }

            TransportProtoSelector {
                objectName: "mieruTransportSelector"
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 24
                rootWidth: root.width
                allowCombined: true
                currentIndex: transportProto === "tcpandudp" ? 2 : transportProto === "tcp" ? 1 : 0
                onCurrentIndexChanged: {
                    var selected = currentIndex === 2 ? "tcpandudp" : currentIndex === 1 ? "tcp" : "udp"
                    if (transportProto !== selected) transportProto = selected
                }
            }

            ParagraphTextType {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 16
                text: qsTr("В любом режиме передаются TCP и UDP приложений. В режиме TCP + UDP Mieru случайно выбирает транспорт до VPS для нового соединения. Это не резервирование: если один транспорт блокируется, выберите другой отдельно.")
            }

            TextFieldWithHeaderType {
                id: portTextField

                Layout.fillWidth: true
                Layout.topMargin: 16
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                enabled: listView.enabled

                headerText: qsTr("Порт сервера (TCP и UDP)")
                textField.readOnly: false
                textField.objectName: "mieruPortEdit"
                textField.text: port
                textField.maximumLength: 5
                textField.validator: IntValidator { bottom: 1025; top: 65535 }

                textField.onEditingFinished: {
                    if (textField.text !== port) {
                        if (!textField.acceptableInput) {
                            errorText = qsTr("Укажите порт от 1025 до 65535")
                            return
                        }
                        errorText = ""
                        port = textField.text
                    }
                }

                checkEmptyText: true
            }

            BasicButtonType {
                id: saveButton
                objectName: "mieruSaveButton"

                Layout.fillWidth: true
                Layout.topMargin: 24
                Layout.bottomMargin: 24
                Layout.leftMargin: 16
                Layout.rightMargin: 16

                enabled: portTextField.errorText === ""

                text: qsTr("Save")

                onClicked: function() {
                    forceActiveFocus()

                    if (!MieruConfigModel.portChanged()) {
                        InstallController.updateContainer(MieruConfigModel.getConfig())
                        return
                    }

                    var headerText = qsTr("Save settings?")
                    var descriptionText = qsTr("All users with whom you shared a connection with will no longer be able to connect to it.")
                    var yesButtonText = qsTr("Continue")
                    var noButtonText = qsTr("Cancel")

                    var yesButtonFunction = function() {
                        if ((ConnectionController.isConnected || ConnectionController.isConnectionInProgress)
                                && ServersModel.processedIndex === ServersModel.defaultIndex
                                && ServersModel.getDefaultServerData("defaultContainer") === ContainersModel.getProcessedContainerIndex()) {
                            PageController.showNotificationMessage(qsTr("Unable change settings while there is an active connection"))
                            return
                        }

                        PageController.goToPage(PageEnum.PageSetupWizardInstalling)
                        InstallController.updateContainer(MieruConfigModel.getConfig())
                    }
                    var noButtonFunction = function() {
                        if (!GC.isMobile()) {
                            saveButton.forceActiveFocus()
                        }
                    }
                    showQuestionDrawer(headerText, descriptionText, yesButtonText, noButtonText, yesButtonFunction, noButtonFunction)
                }

                Keys.onEnterPressed: saveButton.clicked()
                Keys.onReturnPressed: saveButton.clicked()
            }
        }
    }
}
