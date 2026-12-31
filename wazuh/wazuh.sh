#!/bin/bash
set -e

VERSION=v4.14.12
HERE="$(cd "$(dirname "$0")" && pwd)"
BASE="$(cd "$HERE/../.." && pwd)"
STACK="$BASE/wazuh-docker/single-node"

compose() {
	sudo docker compose -f docker-compose.yml -f "$HERE/docker-compose.can-ids.yml" "$@"
}

setup() {
	if [ ! -d "$BASE/wazuh-docker" ]; then
		git -c advice.detachedHead=false clone --depth 1 -b "$VERSION" \
			https://github.com/wazuh/wazuh-docker "$BASE/wazuh-docker"
	fi
	mkdir -p "$BASE/can-ids/logs"
	touch "$BASE/can-ids/logs/alerts.json"
	cd "$STACK"
	if ! grep -q can-ids-logs config/wazuh_cluster/wazuh_manager.conf; then
		cat "$HERE/localfile.conf" >> config/wazuh_cluster/wazuh_manager.conf
	fi
	if ! sudo test -f config/wazuh_indexer_ssl_certs/admin.pem; then
		sudo docker compose -f generate-indexer-certs.yml run --rm generator
	fi
	if ! sudo test -f config/wazuh_indexer_ssl_certs/admin.pem; then
		echo "Certificates were not created. Check the internet connection and run setup again."
		exit 1
	fi
	echo "Setup done."
}

start() {
	sudo sysctl -q -w vm.max_map_count=262144
	cd "$STACK"
	compose up -d
	echo "Open https://localhost:8443 in a few minutes."
}

case "$1" in
	setup) setup ;;
	start) start ;;
	stop) cd "$STACK" && compose stop ;;
	status) cd "$STACK" && compose ps ;;
	*) echo "Usage: $0 setup|start|stop|status"; exit 1 ;;
esac
