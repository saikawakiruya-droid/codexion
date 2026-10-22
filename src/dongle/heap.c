#include "codexion.h"

/*
** Strict total order: smaller key first, then earlier arrival (smaller
** seq), then smaller coder index.
*/
static int	req_before(t_req a, t_req b)
{
	if (a.key != b.key)
		return (a.key < b.key);
	if (a.seq != b.seq)
		return (a.seq < b.seq);
	return (a.id < b.id);
}

static void	heap_swap(t_heap *h, int i, int j)
{
	t_req	tmp;

	tmp = h->data[i];
	h->data[i] = h->data[j];
	h->data[j] = tmp;
}

void	heap_sift_up(t_heap *h, int i)
{
	while (i > 0 && req_before(h->data[i], h->data[(i - 1) / 2]))
	{
		heap_swap(h, i, (i - 1) / 2);
		i = (i - 1) / 2;
	}
}

void	heap_sift_down(t_heap *h, int i)
{
	int	best;
	int	child;

	while (1)
	{
		best = i;
		child = 2 * i + 1;
		if (child < h->size && req_before(h->data[child], h->data[best]))
			best = child;
		child++;
		if (child < h->size && req_before(h->data[child], h->data[best]))
			best = child;
		if (best == i)
			return ;
		heap_swap(h, i, best);
		i = best;
	}
}

int	heap_top_id(t_heap *h)
{
	if (h->size == 0)
		return (-1);
	return (h->data[0].id);
}
