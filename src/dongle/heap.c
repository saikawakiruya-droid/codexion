#include "internal.h"

/*
** Strict total order: smaller key first, then earlier arrival (smaller
** sequence), then smaller coder index.
*/
static int	request_before(t_request a, t_request b)
{
	if (a.key != b.key)
		return (a.key < b.key);
	if (a.sequence != b.sequence)
		return (a.sequence < b.sequence);
	return (a.id < b.id);
}

static void	heap_swap(t_heap *heap, int i, int j)
{
	t_request	saved;

	saved = heap->data[i];
	heap->data[i] = heap->data[j];
	heap->data[j] = saved;
}

void	heap_sift_up(t_heap *heap, int i)
{
	while (i > 0 && request_before(heap->data[i], heap->data[(i - 1) / 2]))
	{
		heap_swap(heap, i, (i - 1) / 2);
		i = (i - 1) / 2;
	}
}

void	heap_sift_down(t_heap *heap, int i)
{
	int	best;
	int	child;

	while (1)
	{
		best = i;
		child = 2 * i + 1;
		if (child < heap->size
			&& request_before(heap->data[child], heap->data[best]))
			best = child;
		child++;
		if (child < heap->size
			&& request_before(heap->data[child], heap->data[best]))
			best = child;
		if (best == i)
			return ;
		heap_swap(heap, i, best);
		i = best;
	}
}

int	heap_top_id(t_heap *heap)
{
	if (heap->size == 0)
		return (-1);
	return (heap->data[0].id);
}
