/******************************************************************************
    Copyright (C) 2026 by OBS Studio Pro contributors

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
******************************************************************************/

#include "ServiceDestinationWidget.hpp"

#include <components/UrlPushButton.hpp>
#include <qt-wrappers.hpp>
#include <widgets/OBSBasic.hpp>

#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace {

enum class ListOpt : int {
	ShowAll = 1,
	Custom,
	WHIP,
};

static const QUuid &CustomServerUUID()
{
	static const QUuid uuid = QUuid::fromString(QT_UTF8("{241da255-70f2-4bbb-bef7-509695bf8e65}"));
	return uuid;
}

} // namespace

ServiceDestinationWidget::ServiceDestinationWidget(OBSBasic *main_, QWidget *parent)
	: QWidget(parent),
	  main(main_)
{
	buildUi();
}

ServiceDestinationWidget::~ServiceDestinationWidget()
{
	if (service_) {
		obs_service_release(service_);
		service_ = nullptr;
	}
}

void ServiceDestinationWidget::buildUi()
{
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);

	// --- Platform selector (the native one) --------------------------
	auto *serviceLabel = new QLabel(QTStr("Basic.Settings.Stream.Service"), this);
	serviceLabel->setBuddy(serviceCombo);
	auto *serviceWidget = new QFrame(this);
	auto *serviceLayout = new QHBoxLayout(serviceWidget);
	serviceLayout->setContentsMargins(0, 0, 0, 0);

	serviceCombo = new QComboBox(serviceWidget);
	serviceCombo->setObjectName("service");
	serviceCombo->setMaxVisibleItems(45);
	serviceLayout->addWidget(serviceCombo);

	// The "more info" button (native; shown for some services).
	auto *moreInfoButton = new UrlPushButton(serviceWidget);
	moreInfoButton->setObjectName("moreInfoButton");
	moreInfoButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
	moreInfoButton->setText(QTStr("Basic.AutoConfig.StreamPage.MoreInfo"));
	moreInfoButton->setVisible(false);
	serviceLayout->addWidget(moreInfoButton);

	layout->addWidget(serviceLabel);
	layout->addWidget(serviceWidget);

	// --- Destination group (server / key / auth) ----------------------
	auto *destinationGroupBox = new QGroupBox(QTStr("Basic.Settings.Stream.Destination"), this);
	auto *destinationLayout = new QFormLayout(destinationGroupBox);

	// Server row: stacked widget with (servicePage: server combo) and
	// (customPage: custom server URL).
	auto *serverLabel = new QLabel(destinationGroupBox);
	serverLabel->setText(QTStr("Basic.AutoConfig.StreamPage.Server"));
	serverStackedWidget = new QStackedWidget(destinationGroupBox);
	serverStackedWidget->setObjectName("serverStackedWidget");

	servicePage = new QWidget(serverStackedWidget);
	auto *servicePageLayout = new QHBoxLayout(servicePage);
	servicePageLayout->setContentsMargins(0, 0, 0, 0);
	server = new QComboBox(servicePage);
	server->setObjectName("server");
	servicePageLayout->addWidget(server);

	customPage = new QWidget(serverStackedWidget);
	auto *customPageLayout = new QHBoxLayout(customPage);
	customPageLayout->setContentsMargins(0, 0, 0, 0);
	customServer = new QLineEdit(customPage);
	customServer->setObjectName("customServer");
	customPageLayout->addWidget(customServer);

	serverStackedWidget->addWidget(servicePage);
	serverStackedWidget->addWidget(customPage);
	destinationLayout->addRow(serverLabel, serverStackedWidget);
	serverStackedWidget->setVisible(false);
	serverLabel->setVisible(false);

	// Service-custom-server row (rtmp_common services that allow a custom
	// server, e.g. Twitch / Amazon IVS).
	auto *serviceCustomServerLabel = new QLabel(QTStr("Basic.Settings.Stream.ServiceCustomServer"),
						      destinationGroupBox);
	serviceCustomServer = new QLineEdit(destinationGroupBox);
	serviceCustomServer->setObjectName("serviceCustomServer");
	serviceCustomServer->setVisible(false);
	destinationLayout->addRow(serviceCustomServerLabel, serviceCustomServer);

	// Stream key / bearer token row.
	auto *streamKeyLabel = new QLabel(destinationGroupBox);
	streamKeyLabel->setText(QTStr("Basic.AutoConfig.StreamPage.StreamKey"));
	streamKeyLabel->setBuddy(key);
	streamKeyLabel->setOpenExternalLinks(true);

	auto *streamKeyWidget = new QFrame(destinationGroupBox);
	streamKeyWidget->setObjectName("streamKeyWidget");
	auto *streamKeyLayout = new QHBoxLayout(streamKeyWidget);
	streamKeyLayout->setContentsMargins(0, 0, 0, 0);

	key = new QLineEdit(streamKeyWidget);
	key->setObjectName("key");
	key->setEchoMode(QLineEdit::Password);
	streamKeyLayout->addWidget(key);

	auto *showButton = new QPushButton(QTStr("Show"), streamKeyWidget);
	showButton->setObjectName("show");
	streamKeyLayout->addWidget(showButton);

	auto *getStreamKeyButton = new UrlPushButton(streamKeyWidget);
	getStreamKeyButton->setObjectName("getStreamKeyButton");
	getStreamKeyButton->setToolTip("");
	getStreamKeyButton->setText(QTStr("Basic.AutoConfig.StreamPage.GetStreamKey"));
	getStreamKeyButton->setVisible(false);
	streamKeyLayout->addWidget(getStreamKeyButton);

	destinationLayout->addRow(streamKeyLabel, streamKeyWidget);

	// Auth row (username/password for custom RTMP servers).
	useAuth = new QCheckBox(QTStr("Basic.AutoConfig.StreamPage.UseAuthentication"), destinationGroupBox);
	useAuth->setObjectName("useAuth");
	useAuth->setVisible(false);
	destinationLayout->addRow(QString(), useAuth);

	auto *authUsernameLabel = new QLabel(QTStr("Basic.Settings.Stream.Custom.Username"), destinationGroupBox);
	authUsername = new QLineEdit(destinationGroupBox);
	authUsername->setObjectName("authUsername");
	authUsername->setVisible(false);
	destinationLayout->addRow(authUsernameLabel, authUsername);

	auto *authPwLabel = new QLabel(QTStr("Basic.Settings.Stream.Custom.Password"), destinationGroupBox);
	auto *authPwWidget = new QFrame(destinationGroupBox);
	auto *authPwLayout = new QHBoxLayout(authPwWidget);
	authPwLayout->setContentsMargins(0, 0, 0, 0);
	authPw = new QLineEdit(authPwWidget);
	authPw->setObjectName("authPw");
	authPw->setEchoMode(QLineEdit::Password);
	authPwLayout->addWidget(authPw);
	auto *authPwShow = new QPushButton(QTStr("Show"), authPwWidget);
	authPwShow->setObjectName("authPwShow");
	authPwLayout->addWidget(authPwShow);
	authPwWidget->setVisible(false);
	destinationLayout->addRow(authPwLabel, authPwWidget);

	layout->addWidget(destinationGroupBox);
	layout->addStretch();

	// --- Wire up signals --------------------------------------------
	connect(serviceCombo, &QComboBox::currentIndexChanged, this, &ServiceDestinationWidget::onServiceChanged);
	connect(useAuth, &QCheckBox::toggled, this, &ServiceDestinationWidget::onUseAuthToggled);
	connect(customServer, &QLineEdit::textChanged, this, [this]() { emit changed(); });
	connect(key, &QLineEdit::textChanged, this, [this]() { emit changed(); });
	connect(authUsername, &QLineEdit::textChanged, this, [this]() { emit changed(); });
	connect(authPw, &QLineEdit::textChanged, this, [this]() { emit changed(); });
	connect(serviceCustomServer, &QLineEdit::textChanged, this, [this]() { emit changed(); });
	connect(server, &QComboBox::currentIndexChanged, this, [this](int) {
		updateServiceVisibility();
		emit changed();
	});

	connect(showButton, &QPushButton::clicked, this, [this, showButton]() {
		if (key->echoMode() == QLineEdit::Password) {
			key->setEchoMode(QLineEdit::Normal);
			showButton->setText(QTStr("Hide"));
		} else {
			key->setEchoMode(QLineEdit::Password);
			showButton->setText(QTStr("Show"));
		}
	});
	connect(authPwShow, &QPushButton::clicked, this, [this, authPwShow]() {
		if (authPw->echoMode() == QLineEdit::Password) {
			authPw->setEchoMode(QLineEdit::Normal);
			authPwShow->setText(QTStr("Hide"));
		} else {
			authPw->setEchoMode(QLineEdit::Password);
			authPwShow->setText(QTStr("Show"));
		}
	});

	// Populate the native service list.
	loadServices(false);
}

void ServiceDestinationWidget::loadServices(bool showAll)
{
	OBSProperties props = obs_get_service_properties("rtmp_common");
	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_bool(settings, "show_all", showAll);

	obs_property_t *prop = obs_properties_get(props, "show_all");
	obs_property_modified(prop, settings);

	serviceCombo->blockSignals(true);
	serviceCombo->clear();

	QStringList names;
	obs_property_t *services = obs_properties_get(props, "service");
	size_t services_count = obs_property_list_item_count(services);
	for (size_t i = 0; i < services_count; i++) {
		const char *name = obs_property_list_item_string(services, i);
		names.push_back(name);
	}

	if (showAll) {
		names.sort(Qt::CaseInsensitive);
	}

	for (QString &name : names) {
		serviceCombo->addItem(name);
	}

	if (obs_is_output_protocol_registered("WHIP")) {
		serviceCombo->addItem(QTStr("WHIP"), QVariant((int)ListOpt::WHIP));
	}

	if (!showAll) {
		serviceCombo->addItem(QTStr("Basic.AutoConfig.StreamPage.Service.ShowAll"),
				     QVariant((int)ListOpt::ShowAll));
	}

	serviceCombo->insertItem(0, QTStr("Basic.AutoConfig.StreamPage.Service.Custom"),
				 QVariant((int)ListOpt::Custom));

	serviceCombo->blockSignals(false);
}

void ServiceDestinationWidget::onServiceChanged(int idx)
{
	if (serviceCombo->currentData().toInt() == (int)ListOpt::ShowAll) {
		loadServices(true);
		serviceCombo->showPopup();
		return;
	}

	updateServerList();
	updateServiceVisibility();
	emit serviceChanged(idx);
	emit changed();
}

void ServiceDestinationWidget::updateServerList()
{
	QString serviceName = serviceCombo->currentText();

	OBSProperties props = obs_get_service_properties("rtmp_common");
	obs_property_t *services = obs_properties_get(props, "service");

	OBSDataAutoRelease settings = obs_data_create();
	obs_data_set_string(settings, "service", QT_TO_UTF8(serviceName));
	obs_property_modified(services, settings);

	obs_property_t *servers = obs_properties_get(props, "server");

	server->clear();

	size_t servers_count = obs_property_list_item_count(servers);
	for (size_t i = 0; i < servers_count; i++) {
		const char *name = obs_property_list_item_name(servers, i);
		const char *server_value = obs_property_list_item_string(servers, i);
		server->addItem(name, server_value);
	}

	if (serviceName == "Twitch" || serviceName == "Amazon IVS") {
		server->addItem(QTStr("Basic.Settings.Stream.SpecifyCustomServer"), CustomServerUUID());
	}
}

void ServiceDestinationWidget::updateServiceVisibility()
{
	bool custom = isCustomService();
	bool whip = isWHIP();

	useAuth->setVisible(custom);
	authUsername->setVisible(custom);
	authPw->setVisible(custom);

	if (custom || whip) {
		serverStackedWidget->setCurrentIndex(1);
		serverStackedWidget->setVisible(true);
	} else {
		serverStackedWidget->setCurrentIndex(0);
	}
}

void ServiceDestinationWidget::onUseAuthToggled()
{
	if (!isCustomService()) {
		return;
	}

	bool use_auth = useAuth->isChecked();
	authUsername->setVisible(use_auth);
	authPw->setVisible(use_auth);
}

QString ServiceDestinationWidget::findProtocol() const
{
	if (isCustomService()) {
		if (customServer->text().isEmpty()) {
			return QString("RTMP");
		}

		QString server = customServer->text();
		if (obs_is_output_protocol_registered("RTMPS") && server.startsWith("rtmps://")) {
			return QString("RTMPS");
		}
		if (server.startsWith("srt://")) {
			return QString("SRT");
		}
		if (server.startsWith("rist://")) {
			return QString("RIST");
		}
	} else {
		OBSProperties props = obs_get_service_properties("rtmp_common");
		obs_property_t *services = obs_properties_get(props, "service");

		OBSDataAutoRelease settings = obs_data_create();
		obs_data_set_string(settings, "service", QT_TO_UTF8(serviceCombo->currentText()));
		obs_property_modified(services, settings);

		const char *protocol = obs_data_get_string(settings, "protocol");
		if (protocol && *protocol) {
			return QT_UTF8(protocol);
		}
	}

	return QString("RTMP");
}

bool ServiceDestinationWidget::isCustomService() const
{
	return serviceCombo->currentData().toInt() == (int)ListOpt::Custom;
}

bool ServiceDestinationWidget::isWHIP() const
{
	return serviceCombo->currentData().toInt() == (int)ListOpt::WHIP;
}

void ServiceDestinationWidget::LoadService(obs_service_t *service)
{
	if (service_) {
		obs_service_release(service_);
		service_ = nullptr;
	}
	loading = true;
	{
		OBSDataAutoRelease settings = obs_service_get_settings(service);
		service_ = obs_service_create_private(obs_service_get_type(service), obs_service_get_name(service),
						       settings);
	}
	OBSDataAutoRelease settings = obs_service_get_settings(service_);

	const char *type = obs_service_get_type(service_);
	bool is_rtmp_custom = (strcmp(type, "rtmp_custom") == 0);
	bool is_rtmp_common = (strcmp(type, "rtmp_common") == 0);
	bool is_whip = (strcmp(type, "whip_custom") == 0);

	const char *service_name = obs_data_get_string(settings, "service");
	const char *server_value = obs_data_get_string(settings, "server");
	const char *key_value = obs_data_get_string(settings, "key");
	const char *bearer_token = obs_data_get_string(settings, "bearer_token");
	const char *username = obs_data_get_string(settings, "username");
	const char *password = obs_data_get_string(settings, "password");
	bool use_custom_server = obs_data_get_bool(settings, "using_custom_server");
	bool use_auth = obs_data_get_bool(settings, "use_auth");

	if (is_rtmp_custom) {
		serviceCombo->setCurrentIndex(0);
		customServer->setText(server_value);
		useAuth->setChecked(use_auth);
		authUsername->setText(QT_UTF8(username));
		authPw->setText(QT_UTF8(password));
	} else {
		int idx = serviceCombo->findText(service_name);
		if (idx == -1) {
			if (service_name && *service_name) {
				serviceCombo->insertItem(1, service_name);
			}
			idx = 1;
		}
		serviceCombo->setCurrentIndex(idx);

		if (is_rtmp_common) {
			int idx = -1;
			if (use_custom_server) {
				idx = server->findData(CustomServerUUID());
			} else {
				idx = server->findData(QString::fromUtf8(server_value));
			}
			if (idx == -1) {
				if (server_value && *server_value) {
					server->insertItem(0, server_value, server_value);
				}
				idx = 0;
			}
			server->setCurrentIndex(idx);
		}

		if (use_custom_server) {
			serviceCustomServer->setText(server_value);
		}

		if (is_whip) {
			key->setText(bearer_token);
		} else {
			key->setText(key_value);
		}
	}

	loading = false;
}

obs_service_t *ServiceDestinationWidget::SaveService() const
{
	const bool isCustom = isCustomService();
	const bool isWhip = isWHIP();
	const char *service_id = "rtmp_common";

	if (isCustom) {
		service_id = "rtmp_custom";
	} else if (isWhip) {
		service_id = "whip_custom";
	}

	OBSDataAutoRelease settings = obs_data_create();

	if (!isCustom && !isWhip) {
		obs_data_set_string(settings, "service", QT_TO_UTF8(serviceCombo->currentText()));
		{
			QString protocol = findProtocol();
			obs_data_set_string(settings, "protocol", QT_TO_UTF8(protocol));
		}
		if (server->currentData() == CustomServerUUID()) {
			obs_data_set_bool(settings, "using_custom_server", true);
			obs_data_set_string(settings, "server", QT_TO_UTF8(serviceCustomServer->text()));
		} else {
			obs_data_set_string(settings, "server", QT_TO_UTF8(server->currentData().toString()));
		}
	} else {
		obs_data_set_string(settings, "server", QT_TO_UTF8(customServer->text().trimmed()));
		obs_data_set_bool(settings, "use_auth", useAuth->isChecked());
		if (useAuth->isChecked()) {
			obs_data_set_string(settings, "username", QT_TO_UTF8(authUsername->text()));
			obs_data_set_string(settings, "password", QT_TO_UTF8(authPw->text()));
		}
	}

	if (isWhip) {
		obs_data_set_string(settings, "service", "WHIP");
		obs_data_set_string(settings, "bearer_token", QT_TO_UTF8(key->text()));
	} else {
		obs_data_set_string(settings, "key", QT_TO_UTF8(key->text()));
	}

	return obs_service_create(service_id, "destination_service", settings, nullptr);
}
