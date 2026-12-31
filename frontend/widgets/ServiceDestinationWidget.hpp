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

#pragma once

#include <obs.h>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QWidget>

class OBSBasic;

/**
 * @brief ServiceDestinationWidget
 *
 * A self-contained, reusable widget that encapsulates the native OBS
 * service-destination controls: platform selector, server/custom-server,
 * stream key / bearer token, and username/password auth.
 *
 * Each instance owns its own obs_service_t. The primary destination is the
 * existing native stream page (unchanged); each added destination is one
 * instance of this widget bound to its own obs_service_t.
 *
 * The platform selector is the *native* one: it is populated by the real
 * LoadServices(showAll) logic (Custom / Show all / full providers / WHIP),
 * not a hand-made QComboBox. This is the RC rule: one native widget per
 * concern.
 */
class ServiceDestinationWidget : public QWidget {
	Q_OBJECT

public:
	explicit ServiceDestinationWidget(OBSBasic *main, QWidget *parent = nullptr);
	~ServiceDestinationWidget() override;

	/**
	 * @brief Load the service settings from the given obs_service_t.
	 * @param service The service to load (must not be null).
	 */
	void LoadService(obs_service_t *service);

	/**
	 * @brief Produce a new obs_service_t from the current widget state.
	 * @return A new obs_service_t (caller owns), or nullptr on failure.
	 */
	obs_service_t *SaveService() const;

	/**
	 * @brief The current service (read-only).
	 */
	obs_service_t *service() const { return service_; }

	/**
	 * @brief Whether the current selection is a custom server.
	 */
	bool isCustomService() const;

	/**
	 * @brief Whether the current selection is WHIP.
	 */
	bool isWHIP() const;

signals:
	/**
	 * @brief Emitted when the user selects a different service.
	 * @param index The new index in the service combo.
	 */
	void serviceChanged(int index);

	/**
	 * @brief Emitted when any field changes.
	 */
	void changed();

private:
	// Native control object-names (matching OBSBasicSettings.ui).
	QComboBox *serviceCombo = nullptr;
	QComboBox *server = nullptr;
	QLineEdit *customServer = nullptr;
	QLineEdit *serviceCustomServer = nullptr;
	QLineEdit *key = nullptr;
	QCheckBox *useAuth = nullptr;
	QLineEdit *authUsername = nullptr;
	QLineEdit *authPw = nullptr;
	QStackedWidget *serverStackedWidget = nullptr;
	QWidget *servicePage = nullptr;
	QWidget *customPage = nullptr;

	OBSBasic *main = nullptr;
	obs_service_t *service_ = nullptr;
	bool loading = false;

	// Internal helpers (mirroring the native OBSBasicSettings logic).
	void buildUi();
	void loadServices(bool showAll);
	void onServiceChanged(int index);
	void updateServerList();
	void updateServiceVisibility();
	void onUseAuthToggled();
	QString findProtocol() const;
};
