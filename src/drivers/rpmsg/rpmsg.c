/*
 * Copyright (c) 2020, STMICROELECTRONICS
 * Copyright (c) 2026, Steve Chou
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file rpmsg.c
 * @brief RPMsg driver between the M33 core and the A55 (Linux) core,
 *        based on OpenAMP.
 *
 * Platform and virtio device setup are adapted from the Zephyr sample
 * samples/subsys/ipc/openamp_rsc_table. Modified: split into a driver API
 * with two endpoints and per-channel receive callbacks.
 */

#include "rpmsg_drv.h"
#include "rpmsg_priv.h"
#include "zephyr/logging/log.h"

LOG_MODULE_REGISTER(openamp, LOG_LEVEL_WRN);

#if CONFIG_IPM_MAX_DATA_SIZE > 0
#define	IPM_SEND(dev, w, id, d, s) ipm_send(dev, w, id, d, s)
#else
#define IPM_SEND(dev, w, id, d, s) ipm_send(dev, w, id, NULL, 0)
#endif

K_THREAD_STACK_DEFINE(thread_mesg_stack, MANAGE_TASK_STACK_SIZE);
K_THREAD_STACK_DEFINE(thread_recv_stack, RECV_TASK_STACK_SIZE);

static struct k_thread thread_mng_data;

static const struct device *const ipm_handle =
	DEVICE_DT_GET(DT_CHOSEN(zephyr_ipc));

static metal_phys_addr_t shm_physmap = SHM_START_ADDR;
static metal_phys_addr_t rsc_tab_physmap;

static struct metal_io_region shm_io_data; /* shared memory */
static struct metal_io_region rsc_io_data; /* rsc_table memory */

static struct metal_io_region *shm_io = &shm_io_data;

static struct metal_io_region *rsc_io = &rsc_io_data;
static struct rpmsg_virtio_device rvdev;

static void *rsc_table;
static struct rpmsg_device *rpdev;

static struct rpmsg_endpoint hb_ept; /* for heartbeat only */
static struct rpmsg_endpoint service_ept;  /* for other usage such as data/command */

static rpmsg_drv_rx_callback_t rx_callbacks[RPMSG_DRV_CH_COUNT];
static bool rpmsg_started = false;

static K_SEM_DEFINE(recv_signal_sema, 0, 1);

static void platform_ipm_callback(const struct device *dev, void *context,
				  uint32_t id, volatile void *data)
{
	LOG_DBG("%s: msg received from mb %d", __func__, id);
	k_sem_give(&recv_signal_sema);
}

static void mesg_received(unsigned char **msg, unsigned int *len)
{
	int status = k_sem_take(&recv_signal_sema, K_FOREVER);

	if (status == 0) {
		rproc_virtio_notified(rvdev.vdev, VRING1_ID);
	}
}

static void new_service_cb(struct rpmsg_device *rdev, const char *name,
			   uint32_t src)
{
	LOG_ERR("%s: unexpected ns service receive for name %s",
		__func__, name);
}

static int notify_remote_mailbox(void *priv, uint32_t id)
{
	ARG_UNUSED(priv);

	LOG_DBG("%s: msg received", __func__);
	IPM_SEND(ipm_handle, 0, id, &id, 4);

	return 0;
}

static int platform_init(void)
{
	int rsc_size;
	struct metal_init_params metal_params = METAL_INIT_DEFAULTS;
	int status;

	status = metal_init(&metal_params);
	if (status) {
		LOG_ERR("metal_init: failed: %d", status);
		return -1;
	}

	/* declare shared memory region */
	metal_io_init(shm_io, (void *)SHM_START_ADDR, &shm_physmap,
		      SHM_SIZE, -1, 0, addr_translation_get_ops(shm_physmap));

	/* declare resource table region */
	rsc_table_get(&rsc_table, &rsc_size);
	rsc_tab_physmap = (uintptr_t)rsc_table;

	metal_io_init(rsc_io, rsc_table,
		      &rsc_tab_physmap, rsc_size, -1, 0, NULL);

	/* setup IPM */
	if (!device_is_ready(ipm_handle)) {
		LOG_ERR("IPM device is not ready");
		return -1;
	}

	ipm_register_callback(ipm_handle, platform_ipm_callback, NULL);

	status = ipm_set_enabled(ipm_handle, 1);
	if (status) {
		LOG_ERR("ipm_set_enabled failed");
		return -1;
	}

	return 0;
}

static void cleanup_system(void)
{
	ipm_set_enabled(ipm_handle, 0);
	rpmsg_deinit_vdev(&rvdev);
	metal_finish();
}

static struct  rpmsg_device *
platform_create_rpmsg_vdev(unsigned int vdev_index,
			   unsigned int role,
			   void (*rst_cb)(struct virtio_device *vdev),
			   rpmsg_ns_bind_cb ns_cb)
{
	struct fw_rsc_vdev_vring *vring_rsc;
	struct virtio_device *vdev;
	int ret;

	vdev = rproc_virtio_create_vdev(VIRTIO_DEV_DEVICE, VDEV_ID,
					rsc_table_to_vdev(rsc_table),
					rsc_io, NULL, notify_remote_mailbox, NULL);

	if (!vdev) {
		LOG_ERR("failed to create vdev");
		return NULL;
	}

	/* wait master rpmsg init completion */
	rproc_virtio_wait_remote_ready(vdev);

	vring_rsc = rsc_table_get_vring0(rsc_table);
	ret = rproc_virtio_init_vring(vdev, 0, vring_rsc->notifyid,
				      (void *)vring_rsc->da, rsc_io,
				      vring_rsc->num, vring_rsc->align);
	if (ret) {
		LOG_ERR("failed to init vring 0");
		goto failed;
	}

	vring_rsc = rsc_table_get_vring1(rsc_table);
	ret = rproc_virtio_init_vring(vdev, 1, vring_rsc->notifyid,
				      (void *)vring_rsc->da, rsc_io,
				      vring_rsc->num, vring_rsc->align);
	if (ret) {
		LOG_ERR("failed to init vring 1");
		goto failed;
	}

	ret = rpmsg_init_vdev(&rvdev, vdev, ns_cb, shm_io, NULL);
	if (ret) {
		LOG_ERR("failed rpmsg_init_vdev");
		goto failed;
	}

	return rpmsg_virtio_get_rpmsg_device(&rvdev);

failed:
	rproc_virtio_remove_vdev(vdev);

	return NULL;
}

static int rpmsg_dispatch(enum rpmsg_drv_channel channel, void *data, size_t len)
{
	rpmsg_drv_rx_callback_t callback = rx_callbacks[channel];

	if (callback == NULL) {
		LOG_ERR("%s: no rx callback for channel %d", __func__, channel);
		return RPMSG_SUCCESS;
	}

	if (callback(data, len) != 0) {
		return RPMSG_ERR_PARAM;
	}

	return RPMSG_SUCCESS;
}

static int rpmsg_heartbeat_callback(struct rpmsg_endpoint *ept, void *data,
				   size_t len, uint32_t src, void *priv)
{
	return rpmsg_dispatch(RPMSG_DRV_CH_HEARTBEAT, data, len);
}

static int rpmsg_other_callback(struct rpmsg_endpoint *ept, void *data,
				   size_t len, uint32_t src, void *priv)
{
	return rpmsg_dispatch(RPMSG_DRV_CH_SERVICE, data, len);
}

static void xcore_rpmsg_manage_task(void *arg1, void *arg2, void *arg3)
{
	ARG_UNUSED(arg1);
	ARG_UNUSED(arg2);
	ARG_UNUSED(arg3);

	unsigned char *msg;
	unsigned int len;
	int ret = 0;

	LOG_INF("[CM33] remote rpmsg is up and running!");

	/* Initialize platform */
	ret = platform_init();
	if (ret) {
		LOG_ERR("Failed to initialize platform");
		ret = -1;
		goto task_end;
	}

	rpdev = platform_create_rpmsg_vdev(0, VIRTIO_DEV_DEVICE, NULL,
					   new_service_cb);
	if (!rpdev) {
		LOG_ERR("Failed to create rpmsg virtio device");
		ret = -1;
		goto task_end;
	}

	/* start the rpmsg clients */
	LOG_INF("[CM33] Responder to Linux started");

	ret = rpmsg_create_ept(&hb_ept, rpdev, PRMSG_NAME_SPACE,
			       PRMSG_HEARTBEAT_SRC_ADDR, PRMSG_HEARTBEAT_DST_ADDR,
			       rpmsg_heartbeat_callback, NULL);
	if (ret) {
		LOG_ERR("[CM33] Could not create heartbeat endpoint: %d", ret);
		goto task_end;
	}

	ret = rpmsg_create_ept(&service_ept, rpdev, PRMSG_NAME_SPACE,
			       PRMSG_OTHER_SRC_ADDR, PRMSG_OTHER_DST_ADDR,
			       rpmsg_other_callback, NULL);
	if (ret) {
		LOG_ERR("[CM33] Could not create heartbeat endpoint: %d", ret);
		goto task_end;
	}

	while (1) {
		mesg_received(&msg, &len);
	}

task_end:
	cleanup_system();

	LOG_INF("[CM33] remote rpmsg is done!");
}

int rpmsg_drv_register_rx_callback(enum rpmsg_drv_channel channel,
				   rpmsg_drv_rx_callback_t callback)
{
	/* After the rpmsg thread is started, NO callback registration is allowed */
	if (rpmsg_started) {
		return -EBUSY;
	}

	if ((channel >= RPMSG_DRV_CH_COUNT) || (callback == NULL)) {
		return -EINVAL;
	}

	rx_callbacks[channel] = callback;

	return 0;
}

int rpmsg_drv_init(void)
{
	LOG_INF("Starting rpsmg threads!");

	memset(&hb_ept, 0, sizeof(struct rpmsg_endpoint));
	memset(&service_ept, 0, sizeof(struct rpmsg_endpoint));

	rpmsg_started = true;

	k_thread_create(&thread_mng_data, thread_mesg_stack, MANAGE_TASK_STACK_SIZE,
			xcore_rpmsg_manage_task,
			NULL, NULL, NULL, RPMSG_RECV_TASK_PRIORITY, 0, K_NO_WAIT);

	return 0;
}


int rpmsg_drv_send(enum rpmsg_drv_channel channel, const void *data, size_t len) {
	struct rpmsg_endpoint *ept;

	if ((data == NULL) || (len == 0)) {
		LOG_ERR("%s: Invalid input params, data (%p), len (%d)", __func__, data, len);
		return -1;
	}

	switch (channel) {
	case RPMSG_DRV_CH_HEARTBEAT:
		ept = &hb_ept;
		break;
	case RPMSG_DRV_CH_SERVICE:
		ept = &service_ept;
		break;
	default:
		LOG_ERR("%s: invalid channel %d", __func__, channel);
		return -1;
	}

	if (ept->rdev == NULL) {
		LOG_ERR("%s: end point is not ready", __func__);
		return -1;
	}

	int ret = rpmsg_send(ept, data, len);

	/* 0 means nothing is sent, and negative number is error */
	if (ret <= 0) {
		LOG_ERR("%s: rpmsg send failed %d", __func__, ret);
		return -1;
	}

	/* return bytes sent */
	return ret;
}
