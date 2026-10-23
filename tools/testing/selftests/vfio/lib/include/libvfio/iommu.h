/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef SELFTESTS_VFIO_LIB_INCLUDE_LIBVFIO_IOMMU_H
#define SELFTESTS_VFIO_LIB_INCLUDE_LIBVFIO_IOMMU_H

#include <linux/list.h>
#include <linux/types.h>

#include <libvfio/assert.h>

typedef u64 iova_t;

struct iommu_mode {
	const char *name;
	const char *container_path;
	unsigned long iommu_type;
	/*
	 * For devices bound to vfio-pci in noiommu mode, i.e. not behind an
	 * IOMMU. Such devices DMA to the addresses programmed into them as
	 * physical addresses.
	 */
	bool noiommu;
};

struct dma_region {
	struct list_head link;
	void *vaddr;
	iova_t iova;
	u64 size;
};

struct iommu {
	const struct iommu_mode *mode;
	int container_fd;
	int iommufd;
	u32 ioas_id;
	struct list_head dma_regions;
};

/*
 * Pass NULL for iommu_mode to use the most preferred IOMMU mode that is
 * available on the current system. iommu_init() fails the test if the mode
 * is not available, so check iommu_mode_is_available() first to skip instead.
 */
struct iommu *iommu_init(const char *iommu_mode);
void iommu_cleanup(struct iommu *iommu);

/*
 * Returns true if the given IOMMU mode is available on the current system,
 * or, if iommu_mode is NULL, if any IOMMU mode is available.
 */
bool iommu_mode_is_available(const char *iommu_mode);

/*
 * Returns a message explaining that the given IOMMU mode is not available,
 * or, if iommu_mode is NULL, that no IOMMU mode is available, e.g. for tests
 * to print when skipping. The returned string may be overwritten by the next
 * call.
 */
const char *iommu_mode_unavailable_msg(const char *iommu_mode);

/* Returns a comma-separated list of the names of all IOMMU modes. */
const char *iommu_mode_names_all(void);

/*
 * Returns a comma-separated list of the names of the IOMMU modes that are
 * available on the current system, or "none" if no IOMMU mode is available.
 */
const char *iommu_mode_names_available(void);

int __iommu_map(struct iommu *iommu, struct dma_region *region);

static inline void iommu_map(struct iommu *iommu, struct dma_region *region)
{
	VFIO_ASSERT_EQ(__iommu_map(iommu, region), 0);
}

int __iommu_unmap(struct iommu *iommu, struct dma_region *region, u64 *unmapped);

static inline void iommu_unmap(struct iommu *iommu, struct dma_region *region)
{
	VFIO_ASSERT_EQ(__iommu_unmap(iommu, region, NULL), 0);
}

int __iommu_unmap_all(struct iommu *iommu, u64 *unmapped);

static inline void iommu_unmap_all(struct iommu *iommu)
{
	VFIO_ASSERT_EQ(__iommu_unmap_all(iommu, NULL), 0);
}

int __iommu_hva2iova(struct iommu *iommu, void *vaddr, iova_t *iova);
iova_t iommu_hva2iova(struct iommu *iommu, void *vaddr);

/*
 * Look up the physical address @iova maps to in the noiommu IOAS of @iommu
 * (IOMMU_IOAS_NOIOMMU_GET_PA, requires CAP_SYS_RAWIO). On success, *@length is
 * the number of physically contiguous bytes from *@pa, at most @max_length.
 */
int __iommu_noiommu_get_pa(struct iommu *iommu, iova_t iova, u64 max_length,
			   u64 *pa, u64 *length);

/*
 * Map @region->size bytes at @region->vaddr at IOVA == PA, and set
 * @region->iova to that PA. Devices in noiommu mode use the addresses that
 * drivers program into them, i.e. to_iova(), as physical addresses, which such
 * a mapping makes right.
 *
 * The buffer must be physically contiguous (e.g. a hugepage or a THP), and a
 * noiommu device must be attached to @iommu already. The memory stays pinned,
 * and so at the same physical address, until iommu_unmap(@region), which must
 * not be called before the device stopped accessing it.
 */
int __iommu_map_identity(struct iommu *iommu, struct dma_region *region);

static inline void iommu_map_identity(struct iommu *iommu, struct dma_region *region)
{
	VFIO_ASSERT_EQ(__iommu_map_identity(iommu, region), 0);
}

struct iommu_iova_range *iommu_iova_ranges(struct iommu *iommu, u32 *nranges);

#define MODE_VFIO_TYPE1_IOMMU "vfio_type1_iommu"
#define MODE_VFIO_TYPE1V2_IOMMU "vfio_type1v2_iommu"
#define MODE_IOMMUFD_COMPAT_TYPE1 "iommufd_compat_type1"
#define MODE_IOMMUFD_COMPAT_TYPE1V2 "iommufd_compat_type1v2"
#define MODE_IOMMUFD "iommufd"

/*
 * iommufd with a device bound to vfio-pci in noiommu mode
 * (vfio.enable_unsafe_noiommu_mode=1 and CONFIG_IOMMUFD_NOIOMMU), whose cdev
 * is /dev/vfio/devices/noiommu-vfioX. Opening it requires CAP_SYS_RAWIO.
 *
 * Not part of FIXTURE_VARIANT_ADD_ALL_IOMMU_MODES(): tests must opt in, since
 * the device DMAs to IOVAs as physical addresses, and tests that DMA to
 * arbitrary or unmapped IOVAs would corrupt memory.
 */
#define MODE_IOMMUFD_NOIOMMU "iommufd_noiommu"

/*
 * Generator for VFIO selftests fixture variants that replicate across all
 * possible IOMMU modes. Tests must define FIXTURE_VARIANT_ADD_IOMMU_MODE()
 * which should then use FIXTURE_VARIANT_ADD() to create the variant.
 */
#define FIXTURE_VARIANT_ADD_ALL_IOMMU_MODES(...) \
FIXTURE_VARIANT_ADD_IOMMU_MODE(vfio_type1_iommu, ##__VA_ARGS__); \
FIXTURE_VARIANT_ADD_IOMMU_MODE(vfio_type1v2_iommu, ##__VA_ARGS__); \
FIXTURE_VARIANT_ADD_IOMMU_MODE(iommufd_compat_type1, ##__VA_ARGS__); \
FIXTURE_VARIANT_ADD_IOMMU_MODE(iommufd_compat_type1v2, ##__VA_ARGS__); \
FIXTURE_VARIANT_ADD_IOMMU_MODE(iommufd, ##__VA_ARGS__)

/*
 * Skip the current kselftest harness test if _iommu_mode is not available,
 * or, if _iommu_mode is NULL, if no IOMMU mode is available. The statement
 * argument is passed to SKIP(), e.g. return.
 */
#define SKIP_IF_IOMMU_MODE_UNAVAILABLE(statement, _iommu_mode) do {		\
	const char *__iommu_mode = (_iommu_mode);				\
										\
	if (!iommu_mode_is_available(__iommu_mode))				\
		SKIP(statement, "%s",						\
		     iommu_mode_unavailable_msg(__iommu_mode));			\
} while (0)

#endif /* SELFTESTS_VFIO_LIB_INCLUDE_LIBVFIO_IOMMU_H */
