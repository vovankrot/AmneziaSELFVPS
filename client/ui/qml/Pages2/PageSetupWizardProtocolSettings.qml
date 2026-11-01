import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import SortFilterProxyModel 0.2

import PageEnum 1.0
import ContainerProps 1.0
import ProtocolEnum 1.0
import ProtocolProps 1.0
import Style 1.0

import "./"
import "../Controls2"
import "../Controls2/TextTypes"
import "../Config"
import "../Components"

PageType {
    id: root

    SortFilterProxyModel {
        id: proxyContainersModel
        sourceModel: ContainersModel
        filters: [
            ValueFilter {
                roleName: "isCurrentlyProcessed"
                value: true
            }
        ]
    }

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
        objectName: "protocolInstallList"

        anchors.top: backButton.bottom
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.left: parent.left

        currentIndex: -1

        model: proxyContainersModel

        delegate: ColumnLayout {
            width: listView.width

            function effectiveInstallProtocol(useAnyTlsVariant) {
                if (useAnyTlsVariant && ContainerProps.containerTypeToString(dockerContainer) === "xray") {
                    return ProtocolEnum.AnyTls
                }
                return ContainerProps.defaultProtocol(dockerContainer)
            }

            function applyProtocolDefaults(useAnyTlsVariant) {
                var effectiveProto = effectiveInstallProtocol(useAnyTlsVariant)

                if (ProtocolProps.defaultPort(effectiveProto) < 0) {
                    port.visible = false
                } else {
                    port.visible = true
                    port.textField.text = ProtocolProps.getPortForInstall(effectiveProto)
                }

                transportProtoSelector.currentIndex = ProtocolProps.defaultTransportProto(effectiveProto)
                port.enabled = ProtocolProps.defaultPortChangeable(effectiveProto)

                var protocolSelectorVisible = ProtocolProps.defaultTransportProtoChangeable(effectiveProto)
                transportProtoSelector.visible = protocolSelectorVisible
                transportProtoHeader.visible = protocolSelectorVisible
            }

            BaseHeaderType {
                id: header

                Layout.fillWidth: true
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                headerText: qsTr("Setup %1").arg(name)
                descriptionText: description
            }

            TextFieldWithHeaderType {
                id: naiveDomainField
                textField.objectName: "naiveWizardDomainEdit"
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 24
                visible: ContainerProps.defaultProtocol(dockerContainer) === ProtocolEnum.NaiveProxy
                headerText: qsTr("Домен (необязательно) — пустое поле использует IP VPS")
                checkEmptyText: false
            }

            BasicButtonType {
                id: showDetailsButton

                Layout.topMargin: 16
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                implicitHeight: 32

                defaultColor: AmneziaStyle.color.transparent
                hoveredColor: AmneziaStyle.color.translucentWhite
                pressedColor: AmneziaStyle.color.sheerWhite
                disabledColor: AmneziaStyle.color.mutedGray
                textColor: AmneziaStyle.color.goldenApricot

                text: qsTr("More detailed")

                clickedFunc: function() {
                    showDetailsDrawer.openTriggered()
                }
            }

            DrawerType2 {
                id: showDetailsDrawer
                parent: root

                anchors.fill: parent
                expandedHeight: parent.height * 0.9
                expandedStateContent: Item {
                    implicitHeight: showDetailsDrawer.expandedHeight

                    BackButtonType {
                        id: showDetailsBackButton

                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.topMargin: 16

                        backButtonFunction: function() {
                            showDetailsDrawer.closeTriggered()
                        }
                    }

                    ListViewType {
                        id: showDetailsListView

                        anchors.top: showDetailsBackButton.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom

                        header: ColumnLayout {
                            width: showDetailsListView.width

                            Header2Type {
                                id: showDetailsDrawerHeader

                                Layout.fillWidth: true
                                Layout.topMargin: 16
                                Layout.rightMargin: 16
                                Layout.leftMargin: 16

                                headerText: name
                            }
                        }

                        model: 1 // fake model to force the ListView to be created without a model

                        delegate: ColumnLayout {
                            width: showDetailsListView.width

                            ParagraphTextType {
                                Layout.fillWidth: true
                                Layout.topMargin: 16
                                Layout.bottomMargin: 16
                                Layout.leftMargin: 16
                                Layout.rightMargin: 16

                                text: detailedDescription
                                textFormat: Text.MarkdownText
                            }

                            Rectangle {
                                Layout.fillHeight: true
                                Layout.leftMargin: 16
                                Layout.rightMargin: 16

                                color: AmneziaStyle.color.transparent
                            }
                        }

                        footer: ColumnLayout {
                            width: showDetailsListView.width

                            BasicButtonType {
                                id: showDetailsCloseButton
                                Layout.fillWidth: true
                                Layout.bottomMargin: 32
                                Layout.leftMargin: 16
                                Layout.rightMargin: 16

                                text: qsTr("Close")

                                clickedFunc: function()  {
                                    showDetailsDrawer.closeTriggered()
                                }
                            }
                        }
                    }
                }
            }

            ParagraphTextType {
                id: transportProtoHeader

                Layout.topMargin: 16
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                text: qsTr("Network protocol")
            }

            TransportProtoSelector {
                id: transportProtoSelector
                objectName: "wizardTransportSelector"
                allowCombined: effectiveInstallProtocol(anyTlsSwitcher.visible && anyTlsSwitcher.checked) === ProtocolEnum.Mieru

                Layout.fillWidth: true
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                rootWidth: root.width
            }

            ParagraphTextType {
                visible: transportProtoSelector.allowCombined
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                Layout.topMargin: 16
                text: qsTr("В любом режиме передаются TCP и UDP приложений. TCP + UDP выбирает транспорт до VPS случайно для нового соединения, без гарантированного резервирования при блокировке.")
            }

            TextFieldWithHeaderType {
                id: port

                Layout.fillWidth: true
                Layout.topMargin: 16
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                headerText: qsTr("Port")
                textField.maximumLength: 5
                textField.validator: IntValidator { bottom: 1; top: 65535 }
            }

            SwitcherType {
                id: anyTlsSwitcher

                // AnyTLS is presented as a XRay-variant toggle (one card, one
                // toggle) instead of a separate wizard entry. Backend swaps the
                // container target in InstallController::install when checked.
                Layout.fillWidth: true
                Layout.topMargin: 24
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                visible: ContainerProps.containerTypeToString(dockerContainer) === "xray"
                checked: visible && InstallController.shouldUseAnyTlsVariant

                text: qsTr("Use AnyTLS variant (experimental)")

                onToggled: {
                    applyProtocolDefaults(checked)
                }
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                color: AmneziaStyle.color.transparent
            }

            BasicButtonType {
                id: installButton

                Layout.fillWidth: true
                Layout.bottomMargin: 32
                Layout.rightMargin: 16
                Layout.leftMargin: 16

                text: qsTr("Install")
                objectName: "protocolWizardInstallButton"

                clickedFunc: function() {
                    if (!port.textField.acceptableInput &&
                            ContainerProps.containerTypeToString(dockerContainer) !== "torwebsite" &&
                            ContainerProps.containerTypeToString(dockerContainer) !== "ikev2") {
                        port.errorText = qsTr("The port must be in the range of 1 to 65535")
                        return
                    }

                    if (naiveDomainField.visible && naiveDomainField.textField.text !== "" && !/^(?:[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?\.)+[a-zA-Z]{2,63}$/.test(naiveDomainField.textField.text) && !/^(?:[0-9]{1,3}\.){3}[0-9]{1,3}$/.test(naiveDomainField.textField.text)) {
                        naiveDomainField.errorText = qsTr("Укажите домен без https:// и пути")
                        return
                    }
                    if (naiveDomainField.visible && port.textField.text === "80") {
                        port.errorText = qsTr("Порт 80 нужен для выпуска сертификата")
                        return
                    }
                    PageController.goToPage(PageEnum.PageSetupWizardInstalling);
                    InstallController.install(dockerContainer, port.textField.text, transportProtoSelector.currentIndex,
                                              anyTlsSwitcher.visible && anyTlsSwitcher.checked, naiveDomainField.textField.text)
                }
            }

            Component.onCompleted: {
                applyProtocolDefaults(anyTlsSwitcher.visible && anyTlsSwitcher.checked)
            }
        }
    }
}
